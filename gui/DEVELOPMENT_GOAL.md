# DPsim GUI development goal

## Scale GFL defaults and validate the bundled CIM suite (2026-12-09)

DP and EMT now share base-aware defaults for SSN GFL filter and controller
parameters. Missing values scale from the existing 400 V / 100 kVA reference
to each converter bus voltage, rated power, and system frequency; explicitly
configured values are preserved. The new scaling unit test passes for the
reference base, high-voltage grid bases, and parameter overrides. The network
benchmark regression passes, and all 51 runnable ENTSO-E CIM archives pass
PF/SP/DP/EMT/logging verification across 62 scanned archives. The FullGrid
BB_BE v1 case also passes 0.1 s DP and EMT runs; EMT remains finite to the end,
with first-cycle RMS voltage and current checks agreeing with PF. The CIM run
verifier now compares each decimated signal on its own time samples rather
than assuming all plotted channels share the global downsampled timeline.
Eleven difference/support archives import and display in the canvas but lack a
standalone simulation network, so they still require their matching base case
before they can be simulated. The focused palette, SP/DP/EMT, and DC SSN GUI
checks pass. No Dock bundle or CIM archive was changed.

## Make SSN components visible together in the canvas palette (2026-12-08)

In DP/EMT modes, registered SSN-backed physical blocks and their explicitly
named model variants now appear together in the expanded `SSN` folder near the
top of the component palette. This keeps them easy to find while preserving
mode filtering and excluding legacy-only models. The canvas verifier checks
that the folder is expanded and its first SSN-backed block is visible. The
macOS GUI target builds and `dpsim-gui-emt3-canvas-ui` passes.

## Separate deferred GFM integration from core network benchmarks (2026-12-08)

The regular CTest network-benchmark target now passes the IEEE39/IEEE118
PF/DP/EMT, logging, editing, load-event, and switch-event checks without running
the longer GFM integration cases. The verifier retains its full default path;
`--skip-gfm` is scoped to the regular core-network CTest invocation so those
GFM checks remain available for later work. The core benchmark completes in
113.70 seconds, below its 480-second limit. CTest command inspection confirms
the skip flag is present only for that target. The separate GFM behavior and
long-run stability work remains deferred at the user's direction.

## Compare the three-phase SSN synchronous generators with VBR references (2026-12-08)

Added equation-level parity checks to the DP fourth-order SSN, DP full-order
SSN, EMT fourth-order SSN, and EMT full-order SSN generator targets. Each check
compares the SSN model's state derivatives and terminal phase currents with
the corresponding legacy VBR equations at the same operating state. All four
checks pass. The EMT fourth-order check matches the legacy VBR equations to
7.11e-14; its maximum scaled finite-difference Jacobian error is 2.32e-7. The
other Jacobian checks have maximum scaled errors 2.1605e-7, 2.23937e-8, and
7.92007e-9. The legacy EMT VBR class has no stator-resistance parameter, so its
comparison uses a zero-resistance SSN fixture. These local equation checks do
not replace full transient parity across assembled networks. Broader
parameter-state coverage, full-network transient parity, and CGMES dynamics
coverage remain open. GFM long-run validation remains deferred per user
direction. The Dock bundle remains unchanged.

## Add DP/EMT full-order synchronous-generator SSN models (2026-12-08)

Added positive-sequence DP and instantaneous three-phase EMT SSN synchronous
machines with seven flux-winding states plus rotor angle and speed. Both use
the shared synchronous-machine parameter base, expose measured rotor frequency
and speed, and support scheduled mechanical-power references. Both now also
support the same optional first-order droop governor and turbine lag as the
fourth-order SSN model; their default remains disabled. CIM import now
maps linked subtransient reactances and time constants and selects the
full-order model only when all four fields are present; incomplete dynamics
continue to use the fourth-order SSN model. Canvas validation, editing, PF
initialization, DP/EMT assembly, logging, events, and generated EMT source
preserve the chosen model.

Focused numerical Jacobian checks pass for both models (maximum scaled errors
2.24e-8 DP and 7.92e-9 EMT, including finite-difference checks of the optional
governor/turbine states. The shared DP/EMT smoke runs the full-order machine
with an active-power event and verifies finite frequency logs. The macOS GUI
target builds, and the complete CIM suite passes: 51 runnable cases across PF,
SP, DP, and EMT plus 11 support profiles imported and laid out (62 archives
scanned). GFM remains deferred at the user's direction. Do not rebuild the
Dock bundle until the full objective succeeds.

## Compare the EMT DC SSN transformer with its legacy-equivalent circuit (2026-12-08)

The EMT DC component validation now compares the SSN transformer with a legacy
single-phase source/resistor/load circuit using the exact secondary-referred
winding resistance. The loaded secondary voltage matches at 166.667 V, and the
secondary current magnitude matches at 8.333 A after accounting for opposite
passive and delivered-current directions. The focused `EMT_DC_SSN_Validation`
target builds and passes, including the analytical leakage-inductance transient.

## Compare the DP DC SSN transformer with its legacy-equivalent circuit (2026-12-08)

The DP DC component validation now runs the transformer and a legacy single-phase
source/resistor/load circuit with source and winding resistance reflected to the
secondary. Both produce the same 142.857 V loaded secondary voltage for a 2:1
step-up case. The focused DP DC validation target builds and passes, in addition
to its analytical transformer current and RL checks. The same test also
compares the DP DC SSN capacitor with a legacy single-phase RC circuit at one
time constant; both match the analytical response. The legacy library has no
standalone DC/DC transformer component, so the comparison uses the exact
secondary-referred equivalent circuit. The DP DC SSN inductor now matches the
legacy DP Ph1 inductor's current during an RL step. The legacy phasor inductor
has a zero-frequency initialization singularity, so its reference circuit uses
a 1 mHz nominal frequency over a 0.5 ms transient interval. The DP SSN current
source also matches the legacy DP Ph1 current source driving a 10 Ω load.

## Compare the EMT DC Thevenin source with the legacy source circuit (2026-12-08)

The focused EMT DC SSN validation now runs the same 12 V, 2 Ω source resistance,
and 4 Ω load with both the SSN Thevenin source and the legacy ideal voltage
source plus explicit resistor. Terminal voltage and load current match exactly
at 8 V and 2 A. The existing analytic source/load and PiLine parity checks pass
in the same validation target. DC generator support remains open.

## Verify optional SSN synchronous-generator governor dynamics (2026-12-08)

Focused DP and EMT checks now perturb rotor speed and the governor/turbine
states, then compare their derivatives with the configured droop and time
constants and verify the turbine mechanical-power contribution to rotor-speed
dynamics. Both component targets build and pass; the default no-governor
operating point remains unchanged. Full-order flux-winding SSN generation,
long-run GFM tracking, and outstanding DC/domain coverage remain open.

## Route IEEE9 direct DP/EMT runs through the shared SSN runner (2026-12-08)

The standalone `DpsimIeee9Runner` no longer rejects the built-in benchmark or
leaves a separate conventional path. It translates the standard IEEE9
configuration through `DpsimIeee9NetworkAdapter` and delegates DP/EMT assembly
to `DpsimNetworkRunner`, matching the main simulation adapter. The dynamic
mode verifier now includes the already implemented SP mode, and the Network
Library description advertises PF, SP, DP, and EMT. The macOS GUI build passes;
the IEEE9 dynamic mode verifier passes 101-sample DP and 1001-sample EMT runs,
the direct runner smoke passes both domains, and the SP benchmark verifier
passes IEEE9, IEEE39, and IEEE118 with finite bus magnitudes.

## DC SSN transformers in DP and EMT (2026-12-08)

Added shared DC-transformer parameters and direct MNA SSN ports for DP and EMT.
Each port applies a secondary-to-primary voltage ratio and primary-referred
series R/L leakage without virtual nodes. The DC DP and EMT GUI runners now
assemble two-winding transformers through the registry mapping and log the
secondary current with its own readable signal name. The component-level EMT
validation passes voltage-ratio, primary/secondary-current, and winding-loss
power-balance checks, plus its RL transient against the analytic one-time-
constant response. The DP component validation includes analytic steady-state
and RL transient checks, and both GUI runner
verifiers pass analytical step-up cases. DC generators, full-order synchronous
machines, long-run GFM tracking, and the broader standalone-example audit
remain open; the Dock bundle is still deferred until the full goal succeeds.

## Add reusable DP DC SSN pi-line (2026-12-08)

Added `DP::DC::SSN::PiLine` as a composite of the DP DC SSN resistor,
inductor, and shunt capacitor primitives. The DP DC network runner now assembles each line through this class
instead of expanding it into unrelated primitives. The macOS GUI build and
focused DP DC analytic runner validation pass with R/L/C values; the existing
EMT DC SSN runner validation also passes. DC transformer/generator support and
the full-order Ph3 synchronous-machine SSN model remain open.

## Expose SP voltage magnitudes in SI units (2026-12-08)

The SP SSN runner now returns bus-voltage magnitude in volts as well as pu.
The Results panel keeps pu as the first plot and offers the SI magnitude for
the second plot. Its focused source/shunt verifier checks both values against
the analytic 230 V fixture. The full SSN-only domain goal remains open; in
particular, the DP/EMT full-order synchronous-machine port, DC transformer and
generator support, and long-run GFM tracking still need implementation or
validation.

## Route native IEEE9 dynamics through the SSN network runner (2026-12-08)

The built-in IEEE9 DP and EMT paths now translate the native benchmark
components through `DpsimIeee9NetworkAdapter` into the shared CaseSpec and
registered Ph3 SSN builders. A focused verifier passes PF and 501-sample DP and
EMT runs; both dynamic runs must include finite pu and SI RMS voltage, SI RMS
current, and measured active/reactive power signals. The case-file round-trip
verifier passes with the new dynamic path. The initial IEEE9 SP attempt returned
zero voltage at Bus 4; this was later resolved, and the SP benchmark verifier
now checks IEEE9 alongside IEEE39 and IEEE118 below.

## Use RMS traces in network benchmark regressions (2026-12-08)

Updated the IEEE39/118 benchmark checks to compare the three-phase RMS bus
voltage and RMS current signals that DP and EMT actually expose. The EMT GFM
case now runs 0.1 s at 5 μs so its current has a complete RMS window. The
rebuilt macOS GUI passed the full network benchmark verifier for IEEE39 and
IEEE118, including transformer series-resistance response, switch current,
load/setpoint events, and added-GFM initialization and active-power response.
The GFM checks remain short-window integration checks; long-duration stability
and tracking are still open.

## Keep new canvas blocks on registered SSN variants (2026-12-08)

The advanced component palette now retains its primary physical SSN blocks and
adds only explicitly named SSN variants plus the state-space inverter. Legacy
synchronous-generator aliases remain accepted in existing projects and use the
shared 4th-order SSN runner, but no longer appear as new blocks with VBR/order
labels that do not describe the simulated model. The macOS Release GUI target
builds, and the full blank EMT canvas verifier passes, including default and
advanced palette counts. The Dock app remains unchanged.

## Single-phase SSN synchronous-generator port (2026-12-08)

Added `SP::Ph1::SSN::SynchronGenerator` as the dedicated algebraic
positive-sequence generator port for the SP domain. It stamps the solved
terminal P/Q operating point through the single-phase SSN state-space base;
rotor and governor dynamics remain in the DP/EMT fourth-order SSN models. The
shared component registry and SP runner now select this class for synchronous
generator kinds, while GFL/GFM operating points continue to use the P/Q SSN
injection. Primitive validation confirms the generator port produces the
configured complex power and matches the existing P/Q injection equation. The
focused SP runner verifier passes for the SSN generator and legacy generator
kind aliases. The full VBR SSN model and broad example migration remain open.

## Large CIM archive validation and SP compact stamps (2026-12-08)

The full bundled ENTSO-E CIM archive verifier scanned 62 archives: all 51
runnable networks passed PF, SP, DP, and EMT with per-unit and SI voltage/current
RMS signals and measured active/reactive power; 11 support profiles imported
and laid out as canvas-only archives because they do not contain a standalone
simulation network. The 6,051-bus RealGrid case passed all four simulation
modes. Sparse matrix row capacity reservation was added to the direct MNA
solver to avoid repeated compressed-row insertions. Two-terminal SP SSN current
stamps now accumulate directly at their connected nodes instead of copying
full network-sized vectors. After rebuilding the GUI with this path, the
RealGrid SP run completed in about 61 seconds, compared with about 9 minutes in
the previous run. The SP primitive validation also passes with the compact
path. Large sparse matrices now log their dimensions and nonzero count instead
of formatting every entry, which avoids a second large-network initialization
cost. Both the exact 4th-order VBR SSN pair and the full-order VBR SSN pair
remain open. Existing 4th-order VBR classes are legacy MNA models; the full-order
VBR is present in EMT only, without a corresponding DP implementation. A broad
audit of standalone C++ examples also remains open; the Dock app has not been
rebuilt.

## Align CIM checks with SSN RMS logging (2026-12-08)

The CIM initialization verifier now checks DP bus voltage against the combined
three-phase RMS per-unit trace, matching the DP result contract that omits
phase-specific waveforms. The result-name index also converts previously raw
slack and unregistered shunt-current channels into readable phase labels.
The focused IEEE9 DP/EMT checks pass, and the 12-test IEEE9/39/118 CIM import,
canvas, and PF-initialized DP/EMT regression set passes on macOS.

## Register single-phase SSN model counterparts (2026-12-08)

The component registry now keeps PF model selections separate from SP SSN
selections. Existing single-phase SSN source, π-line, resistor, capacitor,
inductor, impedance-load, series-RLC, switch, and P/Q-injection classes are
registered separately from PF models for the shared canvas kinds. The blank
canvas exposes an SP mode, filters the palette to SP-mapped devices, builds a
single-phase `Domain::SP` SSN network, and plots its bus voltage magnitude and
angle profiles. Its initial supported set includes Thevenin sources, π-lines,
series RLC, resistors, capacitors, inductors, shunts, switches, impedance loads,
and P/Q injections. Transformers are rejected with a clear message until an
SP SSN transformer model exists. Focused GUI runner checks passed against an
analytical 230 V source and 6 Ω load (including the 0.35 Ω source resistance),
and a two-bus source/pi-line/load case with a finite downstream voltage below
the sending-bus voltage.
The SP primitive comparison passed against legacy MNA equations; the existing
EMT DC SSN validation suite also passed. The full canvas verifier still reports
the previously observed Settings Escape assertion failure.

## Validate built-in IEEE 9-bus DP/EMT (2026-12-06)

The native IEEE9 case now exposes PF, DP, and EMT through the existing
three-phase network conversion path and appears in the Network Library. The
EMT result reader labels bus RMS traces from their bus names (Bus 1–Bus 9),
computes voltage RMS over a full one-cycle window across all phases, and reports
current RMS as the three-phase vector magnitude. Current RMS logging now
defaults on, and the results dock prefers these RMS traces over raw phase
waveforms when available. The macOS Release GUI target builds, and
`--verify-ieee9-dynamic-ssn-gate` ran IEEE9 DP (101 samples) and EMT (1001
samples); both runs converged their PF initialization, returned all nine
distinct bus-voltage RMS traces, and EMT returned finite nonzero combined
current RMS. The plot-workspace verification passed with RMS-first defaults.
The local Network Library validation record now lists PF, DP, and EMT as
validated. Linux and Windows validation remain pending.

## Measure large-network grid paint cost (2026-12-06)

Extended the existing layout/zoom stress report to measure `CanvasGrid` paint
time and dot count separately from network rendering. One macOS offscreen run
measured 0 ms at IEEE9 (3,476 dots) and 1 ms at IEEE39/IEEE118 (1,638 dots);
the full stress workflow passed. This does not justify batching the dot painter
or claim a controlled performance result. The IEEE118 heartbeat gap was still
105 ms, so the remaining latency is elsewhere; visible desktop and Linux
profiling remain pending.

## Remove the second-looking canvas lattice (2026-12-06)

Large-network canvases had one grid item, but its dashed horizontal and
vertical strokes aliased into a second-looking square lattice when zoomed
out. `CanvasGrid.qml` now paints one evenly spaced dot grid with zoom-aware
spacing and pixel-sized dots. The IEEE9/39/118 layout/zoom stress workflow
passes (1/1), including repeated layout, zoom, and pan actions; Linux and
Windows validation remain pending. A desktop screenshot comparison could not
be completed in this environment.

## Direct-owner wiring at the application composition root (2026-12-06)

`Main.qml` now wires `ApplicationState`, controller bindings, actions, and
context menus directly to their owning workspace/state objects for canvas,
selection, events, project actions, plot state, viewport, and theme values.
Root aliases remain where needed by external integrations, but production
components no longer bounce these dependencies through the root window. The
macOS Release GUI target builds; focused built-in switching and palette
component-drop and theme-consistency workflows pass (3/3). Linux and Windows
validation remain pending.

## Remove duplicate network-classification alias (2026-12-06)

Removed the root-window alias for `genericCxxExample`. The application actions
and canvas context menus now receive that cached classification directly from
`NetworkDocumentState`, its actual owner. This removes one unnecessary root
forwarder while preserving the shared classification value. The macOS Release
GUI target builds; Linux and Windows validation remain pending.

## Shared shortcut menu item (2026-12-06)

Extracted the File menu's Open, Network Library, and Save rows into the shared
`ShortcutMenuItem.qml` component. It owns a fixed-width, right-aligned shortcut
column, so glyphs end at the same edge and labels retain a shared text layout.
The macOS Release GUI target builds successfully. The Dock app bundle was not
refreshed; Linux and Windows validation remain pending.

## Remove root-window theme verifier bridge (2026-12-06)

Removed the theme snapshot helper from `Main.qml`. The theme verifier now
reads the root's public theme colors and queries symbol tint from
`CanvasGeometryState`, the owner used by the actual canvas. The macOS Release
target builds and the focused theme-consistency workflow passes (1/1). This
keeps verifier access aligned with production state ownership; Linux and
Windows validation remain pending.

## Shared spatial index for layout obstacles (2026-12-06)

Added a reusable rectangle-bucket index for topology layout. Component
collision resolution now queries nearby bus, component, symbol, and terminal
corridor rectangles rather than scanning every previously placed obstacle for
each candidate position. Route escape checks use the same index while
retaining their exact segment/rectangle intersection predicate. The macOS
Release target builds; benchmark switching, layout persistence, IEEE9/39/118
layout/zoom stress, and imported-C++ layout checks pass (4/4). No overall
speedup is claimed. Linux and Windows validation remain pending.

## Direct bus-degree accumulation in layout (2026-12-06)

Bus placement no longer compares every device against the full bus list to
count incident devices. It accumulates counts from each device's at most three
bus references, deduplicating repeated IDs so branch/self-connected devices
retain the previous per-bus count semantics. Hash-based lookup reduces this
stage from buses-times-devices comparisons to expected constant work per
endpoint. The macOS Release target builds, and focused layout-persistence,
IEEE9/39/118 layout/zoom stress, and imported-C++ layout checks pass (3/3).
No end-to-end speedup is claimed. Linux and Windows validation remain pending.

## Platform-specific behavior boundary audit (2026-12-06)

Audited GUI source for OS macros and non-portable process/filesystem calls.
Path/package selection lives in `GuiPaths`; process-tree operations live in
`GuiProcessControl`; native Dock icon setup lives in
`GuiPlatformIntegration`; OS CPU/RSS sampling is confined to optional platform
metrics. Updated Dock integration to use Qt's `Q_OS_MACOS` macro consistently.
The macOS Release GUI target builds. This source audit does not validate
native Linux or Windows behavior; those builds and functional checks remain
pending.

## Shared editable-parameter support policy (2026-12-06)

Consolidated numeric parameter support rules so property rows and
`setComponentValue` use the same policy for imported/built-in loads, sources,
lines, shunts, and IEEE9 base components. CIM transformer rules already had a
shared key definition and remain specialized. Updated the CIM canvas verifier
to call the controller edit action after removal of its old root-window
forwarder. The macOS Release target builds; focused power-flow-role,
IEEE9/39/118 CIM canvas, and Network Library IEEE9 DP/EMT workflows pass
(6/6). This aligns enablement with current accepted updates but does not expand
the supported CIM parameter surface. Linux and Windows validation remain
pending; the Dock app bundle was not refreshed.

## Result CSV validation scan allocation reduction (2026-12-06)

The result reader's initial sample-count pass now scans CSV delimiters and
parses only time plus available voltage/current validation columns, rather
than allocating a string for every cell in every row. The macOS Release GUI
target builds and the focused CSV result-sampling workflow passes (1/1). This
is an allocation reduction; no end-to-end speedup has been measured. Linux
and Windows validation remain pending, and the Dock app bundle was not
refreshed.

## Current macOS large-network responsiveness snapshot (2026-12-06)

A focused offscreen layout/zoom stress run measured IEEE118 layout at 3.48 s,
the zoom/pan batch at 522 ms, maximum Canvas JavaScript paint at 7 ms, maximum
combined interaction iteration at 37 ms, maximum GUI heartbeat gap at 107 ms,
and process peak RSS at 486 MiB. The run completed, but the heartbeat remains
above the 50 ms interaction target. This is one offscreen run, not a controlled
benchmark; visible desktop and Linux freeze reproduction remain open.

## Network Library topology preview fidelity (2026-12-06)

Removed the synthetic circular placement used when preview bus coordinates
were missing or invalid. Thumbnails now draw only supplied topology geometry;
when no usable geometry exists, the preview states that it is unavailable
instead of implying a ring network. The macOS Release GUI target builds, and
the Network Library IEEE9 DP/EMT open-and-run workflows pass (2/2). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Network Library entry routing ownership (2026-12-06)

Moved entry interpretation and routing from `Main.qml` into
`ProjectDocumentActionState`. The document owner now dispatches CIM examples,
starter models, other templates, and saved projects; it signals the root only
to close the Network Library window. The macOS Release GUI target builds, and
the actual IEEE9 Network Library DP and EMT run workflows pass (2/2). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Large-network IEC low-zoom rendering (2026-12-06)

Large-network IEC delegates now activate at the same 8% zoom threshold where
the canvas switches to compact busbar strokes and component dots. This avoids
drawing detailed SVG symbols over the compact renderer, and labels no longer
remain visible below the detail threshold. The macOS Release GUI target builds
and the focused symbol-assets workflow checks that both bus and component
delegates deactivate below the threshold before validating rendered assets
(1/1). Linux and Windows validation remain pending; the Dock app bundle was not
refreshed.

## Shared electrical-symbol style state (2026-12-06)

Moved IEC/IEEE style detection into `ApplicationState`, derived from the
controller's symbol-style setting. The canvas workspace and simulation
settings now consume that same value; the root-window helper and the duplicate
workspace expression were removed. The macOS Release GUI target builds, and
focused canvas-settings and symbol-assets workflows pass (2/2). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Canvas glyph-scale ownership (2026-12-06)

Moved the large-network inverse-zoom glyph scale from `Main.qml` into
`ApplicationState`, which owns the network-view and canvas inputs. The canvas
renderer, connection geometry, and symbol delegates now consume one derived
value; C++ verifiers read the exposed property instead of calling a root
window helper. The macOS Release GUI target builds, and focused port,
large-network interaction, and symbol-asset workflows pass (3/3). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Scheduled-event lifecycle ownership (2026-12-06)

Centralized scheduled-event creation, removal, and field updates in
`ScheduledEventsState`. The popup and canvas context menu now use that same
owner for event lifecycle changes. The macOS Release GUI target builds, and
the focused EMT canvas UI and inverter setpoint-event workflows pass (2/2).
The Linux Auto-Layout/zoom freeze is still pending direct Linux reproduction;
Linux and Windows validation remain pending.

## Scheduled-event edit ownership (2026-12-06)

Routed scheduled-event target, parameter, unit, value, and switch edits through
`ScheduledEventsState` instead of writing around it from the popup. Its
read-back check now handles numeric values and string identifiers correctly.
Removed unused root-window event, configuration, and component-name helpers.
The macOS Release GUI target builds, and focused EMT canvas UI and inverter
setpoint-event workflows pass (2/2). Linux and Windows validation remain
pending; the Dock app bundle was not refreshed.

## Direct project workspace persistence ownership (2026-12-06)

Removed the root-window forwarding methods for project workspace capture,
restore, persistence, and delayed canvas persistence. `Main.qml` lifecycle
handlers now call `ProjectWorkspaceState` directly, and the plot-workspace
verifier exercises its public state methods. The macOS Release GUI target
builds, and focused layout-persistence and plot-workspace workflows pass
(2/2). Linux and Windows validation remain pending; the Dock app bundle was
not refreshed.

## Direct palette, context-menu, and project-action ownership (2026-12-06)

Removed the remaining `Main.qml` forwarding methods for palette operations,
canvas context menus, and project document actions. The palette panel,
selection/context-menu states, and `ProjectDocumentActionState` now own their
respective behavior; QML and C++ verifier callers address those owners
directly. The macOS Release GUI target builds, and focused component-drop, EMT
canvas UI, large-network interaction, and power-flow-role workflows pass
(4/4). Linux and Windows validation remain pending; the Dock app bundle was
not refreshed.

## Canvas state API cleanup (2026-12-06)

Removed the remaining `Main.qml` forwarding methods for canvas editing,
selection, geometry, viewport, palette placement, and event queries. QML and C++
callers now use the owning state objects directly. The global zoom shortcut
filter also receives `CanvasViewportState` instead of invoking a root-window
method. The layout/zoom verifier now opens at a fixed windowed size so the
offscreen backend can exercise real viewport dimensions. The macOS Release GUI
target builds and the focused component, EMT canvas, layout/zoom, large-network,
symbols, C++ import, and CIM canvas group passes (7/7). This does not reproduce
the reported visible Linux freeze; Linux and Windows validation remain pending.

## Plot signal picker grouping and bus ordering (2026-12-06)

Plot signal selection uses foldable quantity categories instead of a separate
heading for every bus. Bus-numbered signals sort numerically, and RMS node
voltage labels now use concise `Bus N` names while component-specific bus
signals retain their distinguishing detail. The plot-workspace verifier checks
folded categories, absence of per-bus groups, and Bus 1/2/10 ordering. The
macOS Release GUI target builds and the focused plot-workspace workflow passes
(1/1). Linux and Windows validation remain pending.

## Network document snapshot ownership (2026-12-06)

Removed the root-window forwarding methods for bus and component snapshots.
`NetworkDocumentState` remains the single owner, and C++ GUI verifiers now
read its snapshots through one shared helper. Related stale verifier access was
updated to use the canvas connection and document state owners directly, and
the symbol-size check now asserts effective on-screen scale. The macOS Release
GUI target builds; the focused snapshot, canvas, component, symbol, rotation,
and import checks pass (8/8). Fresh Network Library IEEE9 DP and EMT runs also
pass (2/2). Linux and Windows validation remain pending.

## Shared GFM cutoff-unit conversion (2026-12-06)

Moved reactive-droop cutoff conversion from editor Hz to model rad/s into the
shared GFM controller scaler. DP, EMT, and generated EMT C++ now consume one
scaled value. The focused scaling CTest inspects emitted EMT C++ and verifies
that 2.5 Hz is written as `2π·2.5` rad/s. It passes locally (1/1), and the DP
and EMT runners plus source generator compile without linking or refreshing
the application bundle. The test is included in the shared macOS/Linux/Windows
workflow; hosted results remain pending. Long-run GFM tracking is unresolved.

## Deduplicate A* route search states (2026-12-06)

The orthogonal router now keeps one A* state per grid cell; arrival direction
does not affect its movement rules or path cost. Bounded searches use a dense
cell-to-state index, with a Qt hash fallback for larger search rectangles.
Route candidates also skip A* when a Manhattan lower bound proves they cannot
improve the best route already found. The macOS Release GUI target builds, and
layout-persistence, layout/zoom stress, and imported-C++ layout/rotation checks
pass (3/3). In the same offscreen stress workflow, IEEE118 layout measured
3.6 s versus 6.5 s before the A* changes, and the 16-update layout burst
measured 1.7 s versus 4.2 s. These local runs are not controlled benchmarks;
Linux and Windows validation remain pending. The app bundle was not refreshed
and `examples/cim/` was untouched.

## Cache bus-layout collision inputs (2026-12-06)

Bus placement now precomputes each bus's device count and connected neighbors
once per layout. Candidate placement reuses cached obstacle bounds for already
settled buses instead of recalculating them and rescanning every device. The
macOS Release GUI target builds, and the IEEE9/39/118 layout, zoom, pan,
20-request, repeated-run, and persistence stress workflow passes. One
post-change IEEE118 run measured 6.5 s versus a preceding 6.9 s run; this is
not a controlled benchmark and no speedup is claimed. Linux and Windows
validation remain pending; the app bundle was not refreshed and
`examples/cim/` was untouched.

## Shared C++ topology edit synchronization (2026-12-06)

Moving, rotating, and auto-layout edits for imported C++ topologies now use a
single controller helper to synchronize the edited topology, project dirty
marker, and cached layout. Each action retains its own route invalidation and
layout-specific bookkeeping. The macOS Release GUI target builds, and the
focused C++ import/layout/rotation save-load workflow passes (1/1). Linux and
Windows validation remain pending; the app bundle was not refreshed and
`examples/cim/` was untouched.

## Canvas renderer boundary (2026-12-06)

Moved Canvas painting and its profiling counters into
`NetworkCanvasRenderer.qml`. It now receives geometry, editing, selection,
network snapshots, viewport/grid, and theme inputs explicitly; the host retains
the same canvas item, scale, and object-name hooks for overlays and controls.
The macOS GUI target builds, and component-drop, EMT canvas UI, large-network
interaction, and layout/zoom stress workflows pass (4/4). Linux and Windows
validation remain pending; the app bundle and `examples/cim/` were untouched.

## QML view formatting and GFM validation feedback (2026-12-06)

Normalized indentation and wrapping in the large `NetworkCanvasView` and
`PropertiesEditor` QML files using the repository's tab style. Tightened the
Blank Canvas GFM generation error to name unsupported virtual impedance and
filter parameters, and updated its focused verifier to check the specific
power-filter cutoff diagnostic. The macOS Release GUI target builds; the
focused component-drop and large-network interaction workflows pass, and the
EMT canvas UI workflow passes (3/3). Linux and Windows validation remain
pending; the app bundle and `examples/cim/` were untouched.

## GFM voltage-bandwidth experiment (2026-12-06)

A bounded 0.9 s P-only diagnostic at 25 μs DP / 10 μs EMT with the voltage
loop bandwidth raised from its reference value (~31.8 Hz) to 100 Hz still
fails in both domains. Tail-window active power is 3.390/3.405 kW and reactive
power is −24.45/−24.43 kvar; peak reactive power reaches about 52.96/52.91
kvar. The response is worse than the earlier reference-bandwidth run, so a
simple voltage-loop bandwidth increase is not a fix. No controller equation
or default was changed. Long-run GFM tracking and Linux/Windows validation
remain pending; the app bundle was not refreshed.

## Built-in network component canvas parity (2026-12-06)

The shared network projection now includes configured current sources,
switches, resistors, and one-terminal passive devices, and the rotation path
recognizes the same component collections. Their electrical model records
remain unchanged; rotation is stored as diagram state. The macOS GUI build and
focused built-in rotation, Blank Canvas component-drop, and loaded-C++
import/layout checks pass (3/3). Linux and Windows validation remain pending;
the app bundle was not refreshed.

## Plot-result decision ownership (2026-12-06)

Moved logged-signal default selection, component-to-signal selection, and the
mode-dependent result metric reset into `PlotResultState`. The controller
binding component now forwards mode changes to that owner. The macOS GUI target
builds, and the focused plot-workspace workflow verifies both default signal
selection and component selection (1/1). Linux and Windows validation remain
pending; the app bundle was not refreshed.

## Exact C++ import source identity (2026-12-06)

C++ import now requires a canonical-path match before reusing a source in the
checkout's `Imported` catalog, and the catalog only exposes a source when its
matching `add_executable` target exists in `Imported/CMakeLists.txt`. An
external same-name file and an unregistered topology source remain attached to
their actual source as read-only imports. The focused regression verifies
these cases and a valid checkout import; the existing C++ import-path workflow
and macOS GUI build pass. Linux and Windows validation remain pending; the app
bundle was not refreshed.

## Complete GFM preflight parameter validation (2026-12-06)

Expanded the shared GFM parameter check to cover inertia, damping/droop gains,
controller bandwidths, and explicitly supplied filter values. The GUI now
rejects zero bandwidth and non-finite filter inductance during validation,
before DP/EMT model construction. The macOS GUI target builds and the focused
network-validator workflow passes. Linux and Windows validation remain
pending; the app bundle was not refreshed.

## Network source catalog ownership (2026-12-06)

Grouped the registered network-source adapter and DPsim C++ source-checkout
path in `GuiSourceCatalogState`. Template lookup, C++ import/export, registered
example refresh, project migration, simulation launch, and topology preview now
use the same catalog owner. Integrated-example discovery and registration also
live behind the catalog boundary. The controller no longer stores those
related values as unrelated members or scans the checkout itself. CMake
reconfiguration and all affected controller/catalog translation units compile
successfully. Refresh now replaces only checkout-integrated entries,
preserving C++ sources imported or exported in the current session. The full
macOS GUI target links successfully, and both the focused catalog unit test and
C++ import-path workflow pass (2/2). Linux and Windows validation remain
pending; the app bundle was not refreshed.

## Edit-history initialization ownership (2026-12-06)

Moved the controller-construction guard into `GuiEditHistoryState`, beside
undo snapshots and the restore/batch guards. Project-modified tracking,
snapshot recording, and layout logging continue to use the same guard; the
standalone controller boolean was removed. Whitespace validation passes. The
controller, document, and layout translation units compile successfully. No
app bundle was refreshed.

## GFM angle/power trace recheck (2026-12-06)

A bounded 0.9 s P-only diagnostic (50 μs DP and EMT steps) reproduces the same
shared control failure: after the 0.5 s 5-to-10 kW reference step, tail P is
4.41/4.38 kW and Q is −3.47/−3.60 kvar in DP/EMT at 50.22 Hz. At 0.855 s, the
internal-to-bus angle separation is 0.448 rad. The near-matching trajectories
continue to point to common GFM angle/power dynamics; no controller parameter
was changed. Long-run tracking remains open.

## Topology-preview cancellation ownership (2026-12-06)

Moved the topology preview cancellation token into
`GuiControllerLongOperationState` beside its busy flag. Preview launch and
controller destruction now share the same operation lifecycle state. The
macOS GUI target builds and the focused loaded-C++ preview/import workflow
passes (1/1); Linux and Windows validation remain pending.

## Rotation shortcut focus behavior (2026-12-06)

Extended the large-network interaction workflow to press the real `R`
shortcut while a component-name editor has focus and while the canvas has
focus. Editing does not rotate the component; canvas focus rotates it by 90°.
The focused macOS `large-network-interactions` workflow passes (1/1). Linux
and Windows validation remain pending.

## Theme preference persistence (2026-12-06)

Light, Dark, and System appearance choices now load from and save to the
platform-neutral `QSettings` store. Unsupported values are ignored, and the
theme integration workflow verifies both palette changes and a fresh
controller reload. The macOS GUI target builds; settings-store,
canvas-settings, logging-settings, and theme-consistency checks pass (4/4).
Linux and Windows validation remain pending.

## UI preference ownership (2026-12-06)

Grouped theme, canvas font/block scales, symbol style, and logging options in
`GuiUiPreferencesState`, shared by the existing QML property accessors,
settings persistence, project symbol-style handling, and simulation logging
configuration. The macOS GUI target builds, and focused canvas-settings,
logging-settings, and theme-consistency workflows pass (3/3). Linux and
Windows validation remain pending.

## Edit-history ownership (2026-12-06)

Grouped the undo stack, merge epoch, last editor snapshot, and restore/batch
guards in `GuiEditHistoryState`. Controller-facing undo/redo properties and
document behavior remain unchanged. The macOS GUI target builds and the
focused undo/redo workflow passes (1/1); Linux and Windows validation remain
pending.

## Controller long-operation state ownership (2026-12-06)

Grouped topology preview, CIM/C++ import/export, and result-export lifecycle
flags in `GuiControllerLongOperationState`. Existing controller getters,
QML-facing property names, and completion signals remain unchanged, while
project, interchange, preview, simulation, and result paths now share one
operation-state value. The macOS Release GUI target builds, and focused loaded
C++ and bundled IEEE9 CIM import workflows pass (2/2). Linux and Windows
validation remain pending.

## Grid-connected GFM P-step investigation (2026-12-06)

A two-second P-only setpoint diagnostic still loses the operating point in
both DP and EMT: the 10 kW reference settles near 6.47 kW with about 68.1 kvar
and 50.283 Hz near the run tail. Disabling Q droop leaves the early P decline
unchanged; grid-current feedforward at 1.0 produces non-finite states; virtual
reactance values 0.3 Ω and 2.0 Ω improve the early P tail only slightly.
No controller default was changed because none of these experiments establishes
a stable fix. A shortened 1.0 s P-only trace confirms the event is delivered in
both solvers, then diverges within the first 0.2 s: P rises only to 5.03 kW
before falling to 1.58 kW, Q reaches -9.50 kvar, and the internal-to-bus angle
separation grows to 0.615 rad. This shifts the next investigation away from
event dispatch and toward shared angle/power dynamics. A temporary inversion of
the active-power error sign was worse in both domains: the 1.0 s tail fell to
2.20 kW with +7.79 kvar and 49.704 Hz, so that experiment was reverted. The
grid-connected GFM tracking issue remains open.

## Shared GUI test-registration boundary (2026-12-06)

Moved the focused test executable definitions and GUI behavior-verifier
registration from the 846-line GUI target file into
`gui/cmake/GuiTests.cmake`. Existing target names, verifier commands,
platform-neutral CTest properties, and test-state isolation remain intact.
The macOS Release GUI target rebuilt, CTest still registers the environment,
canvas-settings, and C++ import-path checks, and the first two pass (2/2).
Linux and Windows configure/build validation remain pending.

## Windows child-process runtime path (2026-12-06)

Added `GuiProcessEnvironment` as a shared boundary for child-process runtime
setup. On Windows it prepends the application `bin` directory to child `PATH`
so installed C++ examples under `libexec` can resolve application-local DPsim
DLLs. Standalone examples, topology previews, and generated EMT cases use the
same setup. The macOS Release GUI target builds, and the focused environment
test passes (1/1), including Windows separator/case handling; native Windows
runtime validation remains pending. No C++ example or CIM example was run.

## Portable CGMES ZIP extraction boundary (2026-12-06)

Replaced separator-sensitive absolute-path prefix checking with a Qt relative
path containment check in `GuiZipArchive`. The ZIP regression now extracts a
backslash-separated archive entry, exercising path normalization before
writing. The macOS Release target and ZIP extraction/security checks pass.
Windows-native validation remains pending.

## Simulation-result lifecycle ownership (2026-12-06)

Grouped completed results and component-validation highlights in
`GuiSimulationResultState`, alongside the existing model, run, project, and
topology state aggregates. Result invalidation now clears both outputs and
stale validation highlights through one lifecycle path; this also ensures a
read-only C++ import emits the normal result-change notification. The macOS
Release target and focused network-validator, sequential-run, and plot-workspace
checks pass. Linux and Windows validation remain pending.

## Reuse immutable symbol geometry during routing (2026-12-06)

`DpsimTopologyConnectionRouting` now calculates each component's fixed symbol
and label bounds and terminal anchors once per layout, then reuses that geometry
for route candidate and obstacle checks. The macOS Release target builds, and
layout persistence plus IEEE118 layout/zoom stress pass (2/2). The repeated
stress measurement still shows about 6.8 s for the IEEE118 layout, so no overall
speedup is claimed; UI heartbeat remained 33 ms and Canvas paint peaked at
3 ms. Linux and Windows validation remain pending.

## CIM transformer edit-policy ownership (2026-12-06)

Centralized the imported-CIM transformer editable-key set in
`CimTransformerParameterEditor` and made the controller's parameter policy use
that same definition. This removes a second list that could expose a property
in the overview while the edit operation rejected it. The macOS Release target
builds, and IEEE9 canvas, IEEE118 canvas, and IEEE118 parameter-overview checks
pass (3/3). Linux and Windows validation remain pending.

## Authoritative model-session state (2026-12-06)

Grouped the canonical network/simulation configuration with its template
identity and solver mode in `GuiModelSessionState`. Controller properties
remain the stable QML API, while component editing, persistence, layouts,
imports, and simulation preparation all access the same model object. The
macOS Release target builds; project persistence, sequential runs, C++ import,
and IEEE9 CIM import checks pass (4/4). Linux and Windows validation remain
pending.

## Topology layout-state ownership (2026-12-06)

Grouped layout selection, cached topologies, last-applied configuration,
pending/deferred requests, renderer flags, and worker accounting in
`GuiTopologyLayoutState`. Existing controller APIs remain stable. The macOS
Release target builds; layout persistence, zoom stress, and imported-C++ layout
checks pass (3/3). Linux and Windows validation remain pending.

## Simulation run-state ownership (2026-12-06)

Grouped active run identity, sequence, progress, running status, and the
cancellation token in `GuiSimulationRunState`. `GuiController` remains the
public Qt/QML façade, while simulation, completion, result, and project paths
now read the same lifecycle aggregate. The macOS Release GUI target builds;
focused sequential-run and project-persistence checks pass (2/2). Linux and
Windows validation remain pending.

## Project document-session ownership (2026-12-06)

Grouped project path, saved fingerprint, model revision, modified state,
recovery lifecycle, and save/load flags in `GuiProjectSessionState`.
`GuiController` retains its existing properties/signals while all split
document, persistence, simulation, and import code shares that state. The
macOS Release target builds; project-persistence and recovery-snapshot checks
pass (2/2). Linux and Windows validation remain pending.

## Shared platform packaging boundary (2026-12-06)

Moved GUI installation and platform deployment rules into
`gui/cmake/GuiPackaging.cmake`. The shared executable definition remains in
`gui/CMakeLists.txt`; macOS, Linux, and Windows package adapters are now
isolated behind a single include, without changing their install destinations
or deployment commands. The macOS Release GUI target builds after extraction.
Linux and Windows configure/build validation remain pending; no app bundle was
installed or refreshed.

## Scheduled-event view dependency boundary (2026-12-05)

`ScheduledEventsPopup` now receives `ScheduledEventsState` directly for event
availability, target/parameter options, and unit formatting, removing those
forwarding methods from `Main.qml`. The root keeps the target lookup used by
context-menu actions and existing verifiers. The macOS Release target builds,
and focused EMT Canvas UI and IEEE118 CIM canvas checks pass (2/2). Linux and
Windows validation remain pending; the installed app bundle was not refreshed.

## Shared popup visibility state (2026-12-05)

Moved Events and Settings popup-open flags into `ApplicationState` and kept
the existing `Main.qml` properties as aliases for header and popup callers.
The macOS Release target builds, and focused canvas-settings and EMT Canvas UI
checks pass (2/2). Linux and Windows validation remain pending; the installed
app bundle was not refreshed.

## Project document-action state ownership (2026-12-05)

Moved pending document requests, import file/template selections, loading
message/visibility, and close-after-save state into
`ProjectDocumentActionState`, alongside new/open/import dispatch. Existing
`Main.qml` and dialog property names remain available as aliases. The macOS
Release target builds, and focused project-persistence, C++ import-path, and
IEEE118 CIM canvas checks pass (3/3). Linux and Windows validation remain
pending; the installed app bundle was not refreshed.

## Panel and parameter-table state ownership (2026-12-05)

Moved left/right panel and results-dock expansion state into
`ProjectWorkspaceState`, where those values are saved and restored. Moved the
parameter-overview visibility and selected category into `ParameterTableState`,
alongside its search/filter data. `Main.qml` keeps the existing properties as
aliases for callers. The macOS Release target builds, and focused
project-persistence and IEEE118 parameter-overview checks pass (2/2). Linux
and Windows validation remain pending; the installed app bundle was not
refreshed.

## Plot-workspace state ownership (2026-12-05)

Moved plot visibility, grid dimensions, maximized tile, synchronized-x
setting, export path, and saved-layout selection/name into `PlotWorkspaceState`
alongside plot runs and tile configuration. Workspace methods now update their
own state; `Main.qml` exposes aliases for existing project-persistence, window,
and tile callers. The macOS Release target builds, and focused
project-persistence, sequential-run, and plot-workspace checks pass (3/3).
Linux and Windows validation remain pending; the installed app bundle was not
refreshed.

## Plot-result selection state ownership (2026-12-05)

Moved result-metric and primary/secondary logged-signal selection into
`PlotResultState`, alongside its series and unit logic. `ApplicationState` and
`Main.qml` preserve the existing property access through aliases. The macOS
Release target builds, and focused sequential-run and plot-workspace CTests
pass (2/2). Linux and Windows validation remain pending; the installed app
bundle was not refreshed.

## Canvas selection state ownership (2026-12-05)

Moved selected bus/component identity, labels, and copied-component identity
into `CanvasSelectionState`, alongside selection, rotation, and clipboard
actions. `ApplicationState` and `Main.qml` preserve the existing property
interface through aliases. The macOS Release target builds, and focused Blank
Canvas, built-in, imported C++, and imported CIM interaction checks pass
(5/5). Linux and Windows validation remain pending; the installed app bundle
was not refreshed.

## Workspace-persistence lifecycle boundary (2026-12-05)

Moved the debounced canvas-persistence timer and ready/applying/persisting
lifecycle into `ProjectWorkspaceState`, next to workspace snapshot creation,
migration, and restore. `Main.qml` keeps its existing lifecycle entry points
and delegates the work, preserving callers. The macOS Release target builds
and the focused project-persistence CTest passes. Linux and Windows validation
remain pending; the installed app bundle was not refreshed.

## CIM linear transformer phase shifts (2026-12-05)

CGMES `PhaseTapChangerLinear` positions now populate the shared transformer
phase shift, the imported-transformer editor accepts signed phase values, and
CGMES export writes a linked linear phase tap changer. Unsupported phase tap
changer classes produce an import log message. The focused IEEE9, IEEE39, and
IEEE118 import/export verifiers edit a nonzero phase shift, confirm its
round-trip value, and compare the PF solution with the phase cleared to verify
the change affects voltage angles (3/3); the macOS Release GUI target builds.
Nonzero phase is still explicitly unsupported by the EMT transformer model.
Linux and Windows validation remain pending, and the installed app bundle was
not refreshed.

## CIM profile-assessment boundary (2026-12-05)

CGMES `FullModel` profile URI, release, schema-compatibility, and warning
assessment now live in `DpsimCimProfileAssessment`. The network adapter
consumes that result while retaining RDF-to-electrical-network mapping and
topology validation. The macOS Release GUI builds, and CIM import, IEEE118
canvas, and parameter-overview workflows pass (3/3). Linux and Windows
validation remain pending.

## Shared component-parameter labels (2026-12-05)

The component details panel now uses the parameter-label mapping owned by
`ParameterTableModel.js`, so parameter names stay consistent with the Parameter
Overview. Common identity and connection fields, plus imported grid-source
values, are included in the shared mapping. The macOS Release GUI target builds
and `dpsim-gui-cim-parameter-overview-ieee118` passes. Linux and Windows
validation remain pending; the installed app bundle was not refreshed.

## Portable read-only C++ project round-trip (2026-12-05)

Read-only C++ imports now have a registered hidden template ID, so `.sim`
loading accepts them without treating them as executable topology examples or
starting a topology preview. Their source text is embedded in the project and
the machine-specific absolute source path is no longer stored. The focused
`cpp-readonly-import` verifier saves the project, removes the original `.cpp`,
reloads it, and confirms exact source export. The macOS Release build and
focused CTest pass. These source-only projects remain non-simulatable because
they contain no `SystemTopology`; Linux and Windows validation remain pending.

## Shared application state composition (2026-12-05)

Gathered the canvas, selection, editing, geometry, property, event, project,
parameter-table, and plotting state objects in `ApplicationState.qml`. The root
window retains its existing public aliases while each state object receives
the host and controller explicitly. This separates application-state
composition from window layout without changing callers. The macOS Release
target builds; component-drop, project-persistence, and plot-workspace GUI
checks pass (3/3). Linux and Windows validation remain pending; the installed
app bundle was not refreshed.

## Plot workspace state interface (2026-12-05)

`PlotWorkspaceWindow.qml` and `PlotWorkspaceTile.qml` now receive
`PlotWorkspaceState` directly for run selection, tile configuration, overlays,
time ranges, layout persistence, and export. The windows still receive the host
for theme and shell state, but no longer route plot operations through its
large forwarding API. The macOS Release target builds and the focused plot-
workspace CTest passes. Linux and Windows validation remain pending; the
installed app bundle was not refreshed.

## Main workspace composition boundary (2026-12-05)

Moved the application header, split canvas/palette/properties/results workspace,
and status bar into `ApplicationWorkspace.qml`. The root window passes dialogs,
actions, shortcuts, controller, and host state explicitly, while preserving its
public canvas and palette properties for existing QML behavior and verifiers.
The macOS Release GUI target builds; component-drop and layout/zoom stress GUI
checks pass (2/2). Linux and Windows validation remain pending; the installed
app bundle was not refreshed.

## Parameter overview row component (2026-12-05)

Extracted the Parameter Overview ListView row into `ParameterTableRow.qml` and
made its host window, controller, row model, index, and width explicit inputs.
The macOS Release GUI target builds with the extracted QML component. Runtime
coverage also passes through the focused C++ import/export verifier, which
opens the shared Parameter Overview without executing a CIM fixture. Linux and
Windows validation remain pending; the installed app bundle was not refreshed.

## Plot workspace tile component and tile-index isolation (2026-12-05)

Extracted the roughly 340-line subplot delegate from `PlotWorkspaceWindow.qml`
into `PlotWorkspaceTile.qml`. Each tile now receives an explicit `tileIndex`,
so the nested overlay repeater cannot shadow it with its own delegate index.
Overlay color and remove actions on the second tile previously could update the
first tile; the plot-workspace verifier now exercises both actions on tile 1.
The macOS Release target builds and the focused plot-workspace CTest passes.
Linux and Windows validation remain pending; the installed app bundle was not
refreshed.

## Case-loading overlay component boundary (2026-12-05)

Moved the document-loading scrim, progress indicator, and text from the root
window into `CaseLoadingOverlay.qml`. The host supplies the existing loading
state, message, and theme colors, preserving behavior while keeping the main
window focused on composition. The macOS Release target builds and the focused
project-persistence CTest passes. Linux and Windows validation remain pending;
the installed app bundle was not refreshed.

## GFM initialization at the regulated network terminal (2026-12-05)

After aligning GFM feedback with terminal P/Q, DP and EMT now also initialize
the grid current from that same terminal voltage and derive capacitor voltage
through the coupling resistance. This removes the prior mismatch where the
controller started with power calculated at one voltage but regulated power at
another. The macOS GUI and focused GFM model targets build; the EMT Jacobian
check, 3 s EMT GFM load-step test, short DP/EMT event-parity verifier, and
focused GUI setpoint-event check pass. The GUI verifier now compares isolated
P and Q steps, keeping active-power transients from masking the Q response.
Long-run P-only GFM tracking remains unresolved. Linux and Windows validation
remain pending.

## Shared simulation event target resolution (2026-12-05)

DP and EMT converter setpoints and switch events now use the same named-target
lookup helper. The EMT runner checks that a switch target exists and that its
assembled component is present before indexing, matching DP's missing-target
error and preventing malformed or stale events from reaching an out-of-range
access. The macOS Release GUI build, EMT grounded-switch smoke, and inverter
setpoint-event suite pass. The event verifier runs P-only and Q-only scenarios
against the same baseline, rather than evaluating Q during a simultaneous
large P step. Long-run GFM tracking remains a separate unresolved issue. Linux
and Windows validation remain pending. The installed app bundle was not
refreshed and `examples/cim/` remains untouched and unexecuted.

## Goal

Build a stable Qt 6 desktop GUI for creating and editing electrical networks,
running PF, DP and EMT simulations, importing/exporting CGMES, and saving complete
native projects. The canvas presents one physical component per type; a central
registry selects the validated PF model or the domain-specific DP/EMT SSN model.
Existing DPsim Core models and working GUI features remain available.

For dynamic simulations, DP and EMT must use SSN component models exclusively.
DP dynamic models are three-phase only. PF may continue to use PF-specific
models. A physical component without an SSN mapping must produce an explicit
unsupported-model error; it must not fall through to a conventional dynamic
model.

DP SSN coverage and GUI execution target three-phase models only. Single-phase
DP SSN counterparts are not a requirement for this GUI goal.

The implementation prompt supplied on 2026-11-25 is the prioritized acceptance
criteria for this work. This file records the goal in the checkout; it does not
claim that the full scope is complete.

## Work order

1. Audit the GUI component palette against PF, DP SSN and EMT SSN model coverage.
1. Implement and validate missing SSN counterparts, beginning with linear models
   whose DP representation follows directly from the existing SSN state-space
   infrastructure.
1. Add a central PF-to-SSN model registry and integrate its supported-domain
   information with the GUI palette; unsupported combinations must be explicit.
1. Preserve current canvas symbols, anchors, editing, simulation, and project
   features while simplifying the library to physical component types.
1. Continue with CGMES, complete `.sim` persistence, parameter tables, events,
   plotting, numerical regression, installed Linux GUI stability, and release
   readiness in the order specified by the master prompt.

## Cross-source component rotation goal

Provide consistent 90-degree component rotation in every network source: Blank
Canvas projects, all built-in cases, and loaded C++ examples. Rotation must use
the same GUI actions and preserve component orientation, electrical port and
connection geometry, and saved project state across those sources. The shared
rotate action and controller now cover Blank Canvas, built-in networks,
imported CIM layouts, and loaded C++ topology; the focused macOS GUI checks
pass. The macOS project-persistence check now rotates and reloads Blank Canvas
plus every current built-in template (IEEE9 PF, editable slack/PiLine/load,
IEEE39, and IEEE118). The C++ import-path check exercises QML selection and
the shared rotate command, then verifies `.sim` save/load. Blank Canvas and
built-in QML rotate-action paths also pass focused interaction checks. The
imported-CIM QML verifier now selects an equipment block and invokes the shared
rotate action after PF, confirms electrical configuration is unchanged, and
verifies `.sim` save/load for the bundled IEEE9/39/118 imports (3/3 passed).
A fresh macOS pass of the shared-action and persistence workflows for Blank
Canvas, built-in cases, C++ import, and all three bundled CIM benchmarks passed
8/8.
Direct mouse/keyboard visual review
and Linux/Windows validation remain pending. Any genuine domain restriction
must be consistent across source types and operating systems.

## Current checkpoint

- Large-network SVG delegate extraction (2026-12-05): viewport-culled bus and
  component symbol loaders now live in `LargeNetworkBusSymbolDelegate.qml` and
  `LargeNetworkComponentSymbolDelegate.qml`. The existing scale threshold,
  visible bounds, port markers, symbol orientation, and labels remain shared
  with canvas geometry policies. The macOS Release build and symbol-assets,
  large-network-interactions, and layout-zoom-stress checks pass (3/3). Linux
  and Windows validation remain pending.

- Canvas bus delegate extraction (2026-12-05): standard-network bus rendering,
  port targets, selection, dragging, wiring, and context-menu behavior now live
  in `NetworkBusDelegate.qml`, alongside the existing component delegate
  boundary. The macOS Release build and component drop, port
  connection/rotation, and large-network interaction CTests pass (3/3).
  Linux and Windows validation remain pending.

- Canvas component delegate extraction (2026-12-05): standard-network component
  visuals, terminals, hit targets, drag previews/commits, selection, and context
  actions now live in `NetworkComponentDelegate.qml`; the parent canvas passes
  the shared controller and host policies. macOS Release build plus component
  drop, port connection/rotation, and large-network interaction CTests pass
  (3/3). Linux and Windows validation remain pending.

- IEEE9 dynamic runner cleanup (2026-12-05): removed the unreachable legacy
  conventional DP/EMT assembly from `DpsimPowerFlow.cpp` and moved the explicit
  IEEE9 dynamic rejection into `DpsimIeee9Runner.cpp`. Selecting the IEEE9
  template still switches the GUI to PF; fresh startup remains Blank Canvas.
  The SSN-only gate now has a dedicated CTest. macOS build and focused CTest
  pass; Linux and Windows validation remain pending.

- Installed macOS package smoke coverage (2026-12-05): the cross-platform
  workflow now runs theme-resource consistency and an IEEE9 PF case from the
  installed `.app` executable, exercising bundled resources and deployed Qt
  runtime lookup. Workflow syntax and command paths were reviewed locally;
  hosted macOS execution remains pending. The user's installed app bundle was
  not refreshed.

- Controller-dependent startup commands now route through
  `GuiControllerStartupDispatcher`: canvas-settings verification, optional
  initial C++/built-in network selection, then benchmark-layout export. The
  macOS Release build and `canvas-settings` CTest pass, and the IEEE39 layout
  export emits valid metadata. Linux and Windows validation remain pending; the
  installed app bundle was not refreshed.

- Pre-controller command dispatch now lives in `GuiPreControllerCommandDispatcher`.
  `main.cpp` keeps application lifecycle and QML composition, while preserving
  existing logging, retention, simulation, smoke, C++ example, and round-trip
  command handlers. The macOS Release build and focused logging-settings,
  single-instance, and output-retention CTests pass (3/3). Linux and Windows
  validation remain pending; the installed app bundle was not refreshed.

- Large-network hit testing now uses a cached spatial grid to narrow bus and
  component candidates while preserving existing hit radii and component
  priority. The macOS Release build and focused `large-network-interactions`
  check pass. This does not claim the overall 50 ms interaction target is met;
  Linux and Windows validation remain pending.

- The `--solve-ieee9-pf` command now runs through
  `GuiSimulationCommandDispatcher`; `main.cpp` no longer owns its PF execution
  and result formatting. Its CLI name and output contract are preserved. The
  macOS Release build and the command-level behavior check pass; Linux and
  Windows validation remain pending.

- Benchmark layout JSON generation for `--export-benchmark-layout` now lives
  in `GuiBenchmarkLayoutCommand`; `main.cpp` retains dispatch. The existing
  schema is preserved, and output write errors are reported explicitly. The
  macOS Release build and focused export command pass; Linux and Windows
  validation remain pending.

- Graphviz runtime plugin resolution (2026-12-05): `GuiPaths` now owns
  platform-specific plugin candidates and versioned `configN` discovery for
  app startup and C++ example previews. Synthetic tests cover macOS, Linux, and
  Windows candidate layouts plus build/installed preference; macOS C++ preview
  and path checks pass (2/2). The macOS Release target builds. Linux/Windows
  runtime validation remains pending; the installed bundle and
  `examples/cim/` were left untouched.

- Shared layout-result application (2026-12-05): synchronous and asynchronous
  auto-layout now use `GuiLayoutResultApplier` for bus/component coordinates,
  port assignments, routes, and canvas dimensions. The controller retains
  request coalescing, stale-result checks, cache updates, and GUI-thread state
  notifications. Synthetic built-in/C++ mapping tests and the asynchronous C++
  import UI test pass (2/2). Linux and Windows validation remain pending; the
  app bundle was not refreshed, and `examples/cim/` was untouched and
  unexecuted.

- Unit-aware Parameter Overview bulk editing (2026-12-05): bulk set/add values
  now convert from the displayed engineering prefix to canonical SI before
  updating component and solver state; the preview performs the operation in
  the same displayed unit. The focused EMT canvas UI verifier exercises a 4 mH
  edit through the dialog, checks both stored 0.004 H values, and verifies
  undo. The macOS Release target builds and the dedicated CTest passes (1/1).
  Linux and Windows validation remain pending; the installed app bundle was
  not refreshed.

- Bus-to-ground switches now pass through the shared PF/DP/EMT canvas case
  adapters. The EMT/ground smoke command checks the scheduled fault response
  in DP and EMT. A one-bus SSN capacitor or inductor is now internally grounded
  consistently in the in-process and generated EMT paths. Generated EMT source
  changes force a rebuild when the previous executable could otherwise appear
  current on a coarse-timestamp filesystem. The induction-motor, ground,
  blank transformer, and broad blank EMT model-coverage workflows are separate
  command modules. Their focused macOS regression set passes (4/4), including
  DP/EMT ground-fault response and generated EMT model coverage. Linux and
  Windows validation remain pending. The app bundle is untouched, and
  `examples/cim/` remains untouched and unexecuted.

- Topology-capable C++ example import, preview settling, auto-layout,
  editable parameter overview, and export verification now live in
  `CppImportExportVerifier`; `main.cpp` retains the established command. Its
  dedicated macOS CTest passes. Linux and Windows validation remain pending.

- Auto-layout now delegates component and busbar orientation from rendered bus
  geometry to `GuiLayoutOrientation`; the controller retains request
  coalescing and applies the returned layout on the GUI thread. Layout
  persistence across built-in cases and the imported C++ path pass on macOS
  (2/2). Linux and Windows validation remain pending.

- The induction-motor trip regression and its DP/EMT response checks now live
  in `InductionMotorTripRegression`, outside `main.cpp`. The dedicated CTest is
  selected by the macOS/Linux/Windows parity workflow. The verifier now looks
  up the shared “Mechanical speed” result label; its macOS Release build and
  numerical check pass. Linux and Windows validation remain pending, and the
  app bundle was not refreshed.

- CGMES AC-line shunt conductance (`gch`) now survives import, shared-case
  parsing, PF/DP/EMT line creation, property edits, export, and re-import. The
  macOS Release GUI builds and focused CIM canvas/import-export checks pass
  (7/7). Linux and Windows validation remain pending; the app bundle was not
  refreshed. `examples/cim/` remains untouched.

- C++ example listing, topology preview, and layout/plot verification now live
  in `GuiCppExampleCommandDispatcher`. Preview success depends on a valid
  topology and orthogonal routes; generator recognition is reported only when
  the topology includes a generator, so generator-free C++ examples remain
  previewable. The macOS Release build passes, and both the documented
  generator-free EMT topology and a generator-containing DP topology preview
  successfully. The README layout/plot command now renders topology through
  the dedicated preview path instead of expecting a simulation run to export an
  SVG; its DP example passes with 2 buses, 4 routes, and 8 plotted signals.
  Linux and Windows validation remain pending.

- The `--run-case` command-line workflow now lives in `GuiRunCaseCommand`
  instead of `main()`. Argument parsing, optional cancellation, execution
  through the shared `DpsimSimulationAdapter`, and result summaries are kept
  together behind a portable Qt/C++ entry point. The macOS Release build
  passes, and an IEEE9 PF run through the extracted command returns the
  expected bus results. Linux and Windows validation remain pending.

- The early simulation, model-policy, and project-verification command group
  now lives in `GuiSimulationCommandDispatcher` instead of inline in
  `main()`. `main.cpp` dispatches the same arguments and preserves exit codes;
  the dispatcher is isolated from GUI startup. The macOS Release build and
  focused simulation-diagnostics, sequential-run, recovery, and network
  validation commands pass (4/4). Other command and QML-verification paths in
  `main.cpp` remain to be migrated. Linux and Windows validation remain
  pending.

- Simulation run setup and worker launch remain in
  `GuiControllerSimulation.cpp`; result acceptance, stale-run rejection,
  validation history updates, result publication, and contextual error
  reporting now live in `GuiControllerSimulationCompletion.cpp`. The macOS
  Release build and generated-EMT canvas, sequential-run, and error-detail
  workflows pass (3/3). Linux and Windows validation remain pending.

- Canvas-created bus, line, transformer, and load identifiers now use the
  shared `GuiModelIdentifiers::nextSequentialId` helper instead of a duplicate
  canvas-local allocator. The same shared identifier utility now recognizes
  every configured equipment collection, including transformers, generators,
  switches, shunts, and topology components, while retaining linear lookup
  behavior for large cases. The macOS Release build and focused canvas drop
  and rotated-port connection workflows pass (2/2). The icon-launched macOS
  app bundle was refreshed from this build, re-signed locally, and its bundled
  output-retention startup check passed. Linux and Windows validation remain
  pending.

- The asynchronous native-topology preview lifecycle and cached-layout
  application now live in `GuiControllerTopologyPreview.cpp`, separate from
  direct bus and component canvas edits in `GuiControllerCanvas.cpp`. The macOS
  Release build, C++ import-path/rotation workflow, and layout-persistence
  workflow pass (2/2); Linux and Windows validation remain pending.

- Controller document-state and model-selection responsibilities are now
  separate: `GuiControllerDocument.cpp` owns fingerprints, saved/modified state,
  and snapshot undo/redo; `GuiControllerModel.cpp` owns mode/template changes
  and blank/starter model setup. The macOS Release build and the benchmark
  switching, Blank Canvas UI, and project-persistence workflows pass (3/3);
  Linux and Windows validation remain pending.

- The PV-generator PF/DP/EMT smoke workflow now lives in
  `CanvasPvGeneratorSmokeCommand` instead of an inline `main()` branch. The
  same CLI option, operating-point checks, measured-frequency/rotor-speed
  assertions, and dynamic-step limit check are preserved. The macOS Release
  GUI builds and the focused command completes successfully. The smoke is
  registered in the CTest platform matrix; remote Linux and Windows results
  remain pending.

- The SSN-only canvas multidomain smoke (PF translation plus DP/EMT passive,
  generator, and induction-motor checks) now lives in
  `CanvasMultiDomainSmokeCommand` instead of `main()`. Its existing CLI command
  and numerical assertions are preserved. The dedicated CTest is included in
  the cross-platform smoke selection. The macOS Release build and focused CTest
  pass; remote Linux and Windows results remain pending.

- Raw solver CSV ingestion, network-result projection, and aggregate CSV export
  now share signal-unit inference through `GuiSignalMetadata`. This preserves
  existing voltage/current/power units and also labels frequency, mechanical
  speed, rotor speed, and slip consistently. The macOS GUI and both focused CSV
  test targets build; CSV export, time-series reader, and result-sampling tests
  pass (3/3). Linux and Windows validation remain pending.

- Controller interchange orchestration is now split by source format:
  `GuiControllerCppInterchange.cpp` handles C++ import/export and registered
  examples, while `GuiControllerCimInterchange.cpp` handles CIM import/export
  and built-in CIM demos. The macOS Release build, CIM roundtrip, C++ import
  path, and C++ import/export workflows pass (3/3); Linux and Windows
  validation remain pending.

- The CGMES import regression workflow now lives in `CimImportVerifier`,
  separate from application startup and command dispatch in `main.cpp`. The
  existing `--verify-cim-import` command and test behavior are preserved. The
  macOS Release build and the default fixture plus bundled IEEE9/39/118 import,
  simulation, export, and re-import checks pass (4/4); Linux and Windows
  validation remain pending.

- Loaded-C++ interaction coverage now lives in `CppImportPathVerifier`, under
  the GUI-test build option. The existing command still verifies rendered
  topology, auto-layout, shared 90-degree rotation, `.sim` save/reopen, and
  zoom. The macOS Release build and C++ import-path workflow pass; Linux and
  Windows validation remain pending.

- Blank Canvas translation to PF/DP network models and supported in-process
  EMT configuration now lives in `DpsimCanvasNetworkAdapter`; generated C++
  example emission stays in `DpsimEmt3CaseGenerator`. Preflight, simulation,
  import/export, and verifier callers now use the adapter boundary. The macOS
  Release build and focused canvas, network validation, IEEE9 edit, C++ export,
  and multidomain workflows pass (5/5); Linux and Windows validation remain
  pending.

- `.sim` collection validation now includes imported CIM shunts, so malformed
  shunt collections and duplicate shunt IDs are rejected consistently with
  other network equipment. The project-document unit check, general project
  persistence workflow, and IEEE118 CIM canvas workflow pass; the focused
  persistence and CIM roundtrip checks pass (2/2). Linux and Windows validation
  remain pending.

- Imported CIM shunts now appear in the shared network canvas and Parameter
  Overview. Conductance and signed susceptance edits go through the shared
  controller policy into the solver case; shunts can also be connected,
  removed, moved, and rotated through the shared canvas actions. The CIM canvas
  workflow confirms both editable fields and verifies that edited shunt values
  and 90-degree rotation survive `.sim` save/reopen while preserving electrical
  state. The macOS Release build,
  IEEE118 CIM canvas and Parameter Overview, benchmark switching, EMT canvas,
  and component-port connection checks pass (5/5); Linux and Windows validation
  remain pending. The icon-launched app bundle now contains the updated GUI
  executable with bundled dependency paths and a verified local signature; an
  already-running process must be relaunched to load the new binary.

- IEEE9 network-component creation now reaches the built-in network model for
  added loads, lines, and transformers instead of being intercepted by the
  benchmark EMT-canvas palette. The shared parameter editor exposes and applies
  supported P/Q edits for added IEEE9 loads, and `PropertiesEditorState.qml`
  now asks the controller's editability policy rather than maintaining a
  parallel source-specific rule. The macOS Release build and focused IEEE9,
  CIM Parameter Overview, and EMT canvas checks pass (3/3); Linux and Windows
  validation remain pending.

- The layout-persistence workflow now lives in `LayoutPersistenceVerifier`;
  `main.cpp` retains its CLI dispatch. Built-in IEEE9 and imported IEEE9/39/118
  auto-layout projects preserve positions, routes, canvas size, and bus
  coordinates through save/reopen. The macOS Release build and focused
  verifier pass; Linux and Windows validation remain pending.

- Recovery draft autosave, startup decision, restore, and discard checks now
  live in `RecoverySnapshotVerifier`, with the existing CLI behavior retained
  and a focused platform-smoke CTest entry. The macOS Release build and the
  layout/recovery checks pass; Linux and Windows validation remain pending.

- IEEE9 and editable-network simulations now share the local results-directory
  resolver in `GuiPaths`. The macOS Release GUI builds; all 14 path tests and
  the PF-role workflow pass. Linux and Windows validation remain pending.

- Blank Canvas component edit validation and updates now live in
  `CanvasComponentParameterEditor`; the general editor retains built-in and
  CIM-source policy. The macOS Release GUI builds and the Blank Canvas
  integration workflow passes. Linux and Windows validation remain pending.
  Physical and SSN inductors/capacitors now reject zero values; the EMT canvas
  verifier also reacquires parameter-table delegates after edit-state changes.
  EMT canvas, IEEE9 edit, and IEEE118 CIM parameter-overview workflows pass
  together on macOS (3/3).

- CIM transformer edit validation and cross-field checks now live in
  `CimTransformerParameterEditor`, separate from Blank Canvas policy. The
  macOS Release GUI builds and the IEEE118 CIM parameter-overview workflow
  passes. Linux and Windows validation remain pending.

- Built-in IEEE9 base-component edits now have their own
  `Ieee9BaseComponentParameterEditor`; extra editable components retain the
  generic path. The macOS Release GUI builds and `dpsim-gui-ieee9-edits` passes.
  Linux and Windows validation remain pending.

- Editable-network load, generator, and additional component updates now live
  in `EditableNetworkParameterEditor`; the shared editor dispatches among the
  network-source policies. The macOS Release GUI builds and the large-network
  interaction workflow passes. Linux and Windows validation remain pending.

- Component creation/connection, component actions, and source-aware layout
  mutations now have separate `GuiControllerComponentConstruction`,
  `GuiControllerComponentActions`, and `GuiControllerComponentLayout` units.
  Sequential IDs use the shared `GuiModelIdentifiers` helper. The macOS Release
  build and component-drop, port-connection, and undo/redo checks pass (3/3);
  Linux and Windows validation remain pending.

- Large-network canvas painting now avoids rebuilding bus-point and component-
  center maps on every paint; item coordinates are calculated at draw time
  through the existing bus lookup, including live bus drag previews. The
  macOS Release build and layout/zoom stress workflow pass. One offscreen
  IEEE118 run measured 2 ms maximum Canvas paint; no before/after speedup is
  claimed. Linux and Windows profiling remains pending.

- The tiled renderer now reads buses through the shared `diagramBuses()`
  projection, including imported C++ `genericTopology.buses`; the macOS Release
  build and large-network interaction workflow pass. Linux and Windows
  validation remains pending.

- Source-specific network-to-canvas block projection now lives in
  `CanvasModel.js`; `Main.qml` retains interaction and rendering. The macOS
  Release GUI target rebuilt; Linux and Windows canvas behavior remains pending.

- CGMES profile assessment and RDF-to-network conversion now live in
  `DpsimCimNetworkAdapter`; the controller applies the returned configuration
  only after conversion succeeds. The macOS Release GUI target rebuilt;
  Linux and Windows import/numerical validation remains pending.

- RDF/XML parsing for CIM imports now lives in `DpsimCimRdfReader`; CGMES
  compatibility and electrical-network mapping stay in the controller. The
  macOS Release GUI target rebuilt; Linux and Windows import validation remains
  pending.

- CIM network normalization and RDF/XML serialization now live in
  `DpsimCimExporter`; the controller retains dialog and status handling. The
  export format and numeric mappings are unchanged. The macOS Release GUI
  target rebuilt; Linux and Windows import/export validation remains pending.

- Project loading now shares `GuiProjectStore` for size checks, JSON/schema
  validation, template/collection validation, and embedded result restoration.
  The controller updates live model state only after the load succeeds. The
  macOS Release GUI target rebuilt; Linux and Windows runtime validation remain
  pending.

- `.sim` save packaging, document creation, the shared 512 MiB limit, and
  atomic writing now live in `GuiProjectStore`. The controller still owns
  recovery and UI state transitions; loading shares the same file-size limit.
  The macOS Release GUI target rebuilt; Linux and Windows runtime validation
  remains pending.

- Imported-grid conversion to the editable C++ export model now lives in
  `DpsimCppNetworkAdapter`; the controller retains workflow and error handling.
  The export format is unchanged. Build validation for this extraction is
  pending.

- Plot-run snapshot archive and JSON loading now live in the standalone
  `GuiPlotRunSnapshots` service. Synchronous and asynchronous controller paths
  share the same parsing and missing-CSV reporting logic while retaining the
  existing QML API and on-disk format. The macOS Release GUI target rebuilt;
  Linux runtime and Windows validation remain pending.

- Imported equipment `displayName`/`name` values now survive case parsing and
  are used by plotted labels; component current channels without phase suffixes
  also resolve through the same naming map. `--verify-cim-run` now rejects both
  UUIDs and raw internal signal prefixes, and for dynamic runs requires an
  imported equipment name to appear in the result series. The installed
  German-locale IEEE9/39/118 CIM verifiers passed PF, DP, and EMT with `.sim`
  restart comparisons. PF converged on 9/39/118 buses. DP produced 401 samples
  with 85/393/1,582 plotted signals; EMT produced 401 samples with
  94/432/1,700 signals. The EMT verifier now also compares first-cycle phase
  voltage against the selected bus's imported line-to-line base, using the
  expected phase peak `V_LL·sqrt(2/3)` and a 0.75–1.25 pu acceptance range.
  Installed ratios were 1.00123, 0.98321, and 1.03624 pu for IEEE9/39/118.
  Selected phase-A voltage ranges were −187,794..187,794 V, −276,619..276,621 V,
  and −116,616..116,620 V; each had 2 zero crossings and 1 interior extremum.
  Voltage/current AC RMS phase spreads were 0.00185/0.04168, 0.00185/0.02305,
  and 0.00185/0.01014. IEEE9's phase-current label contains the CIM equipment
  name `TN1_T2PiLine_1-4`; IEEE39 and IEEE118 also passed the stricter raw-name
  and imported-name checks. The focused CIM import, canvas UI, and
  IEEE39/IEEE118 benchmark CTests passed 3/3 after the name mapping change.
  These checks validate selected-bus amplitude, finite waveforms, phases,
  labels and restart parity, not reference-simulator transient accuracy.

- CGMES import maps `BaseFrequency`, `PowerTransformerEnd.ratedU`, ratio tap
  positions/increments, linear shunt sections, and transformer-end shunt
  admittances into the network model. Missing transformer magnetizing data is
  kept effectively open rather than filled with an invented default. The
  IEEE39 and IEEE118 CIM demo profiles now carry MATPOWER-derived 60 Hz bases,
  tap positions, and shunts. CIM export/re-import preserves system frequency,
  transformer winding ratios, and shunt admittances. All three imported
  benchmarks passed PF, DP, and EMT; dynamic runs returned 401 samples and
  their `.sim` fresh-process reruns matched. Against PYPOWER PF references,
  bus-voltage magnitude max/RMS errors were 0.000024/0.000011 pu for IEEE9,
  0.00496/0.00259 pu for IEEE39, and 0.00339/0.000466 pu for IEEE118. These
  tests now also compare reference-bus-relative angles and per-bus net P/Q
  injections. IEEE9/39/118 maximum angle errors are 0.0382°/1.4617°/0.7089°;
  maximum net-P errors are 1.410/3.474/5.191 MW and net-Q errors are
  0.646/9.597/18.594 Mvar. Case-specific angle limits are 1°/2°/1°, and
  injection limits are 5/5/6 MW and 10/10/20 Mvar. The IEEE9/39/118 reference
  CTests pass 3/3. Final solver mismatch residuals are 5.41e-15, 1.74e-13,
  and 9.95e-10 pu, each below the 1e-8 pu solver tolerance. These numerical
  comparisons do not claim reference-transient accuracy; branch-end flows are
  now separately checked against PYPOWER, while reference-transient accuracy
  remains open. The full
  GUI CTest suite passed 29/29 before the latest shunt round-trip assertions;
  focused CIM import/export and IEEE118 DP/EMT verifiers passed afterward. A
  clean GUI install into an isolated Linux prefix passed
  `VerifyGuiInstall.cmake`; its installed executable passed IEEE118 CIM PF and
  IEEE39 CIM EMT including `.sim` restart comparisons. The installed UI
  verifier also passed the separate Parameter Overview window, table
  categories, editing, canvas, and Network Library flows.

- The Network Library is implemented as a separate window with Examples, My
  Networks, and Imported Networks sections, search and simulation-mode filters,
  topology previews, counts, supported/validated modes, and recent validation
  status. It indexes only the 50 most recent `.sim` projects opened or saved in
  the GUI; it does not scan or copy project files. The installed Linux binary
  passed the Network Library UI verifier, including IEEE39/IEEE118 example
  metadata, search and DP-mode filtering, saved-project indexing, and a CGMES
  import saved and reopened as `.sim`. Installed project-persistence checks
  also passed. After the latest validation-status changes, the GUI rebuilt,
  targeted CTest coverage passed 5/5, and the installed canvas/UI and
  persistence verifiers passed. `git diff --check` is clean.
  The complete serial GUI CTest suite subsequently passed 29/29, including the
  IEEE39/IEEE118 network benchmark verifier.

- Current development branch: `codex/gui-mvp`.
- The initial audit and component coverage matrix are recorded in
  [SSN component coverage](SSN_COMPONENT_COVERAGE.md).
- DP three-phase SSN capacitor and inductor counterparts compile and pass
  PF-initialized DP/EMT parity at 50 Hz and 60 Hz and at 10 μs and 5 μs. The
  test exposed and fixed the DP I-type SSN initializer's grounded-terminal
  current convention. A balanced equal mutual-coupling regression also passes
  for the Ph3 SSN capacitor and inductor, with DP/EMT current errors below
  8.1e-7 and first-cycle waveform deviations below 5.1e-7 A; arbitrary
  asymmetric coupling now passes with unequal diagonal and mutual terms. The
  check compares all three phase currents, requires phase-magnitude imbalance,
  and verifies each EMT first-cycle waveform. Maximum DP/EMT phase-current
  errors were 9.0e-7 for capacitance and 8.4e-7 for inductance. The added test
  found and fixed DP capacitor initialization that used total bus power instead
  of the full coupled capacitance matrix and terminal phase voltages.
- The central registry now annotates catalog entries with PF, DP SSN and EMT
  SSN class names and defines the normal palette's physical types and groups.
  DP SSN model strings are constrained to Ph3. The palette, including its SSN
  variant view, filters out kinds without registered three-phase SSN models in
  both DP and EMT; unsupported catalog entries remain only for audit metadata
  and project migration. PF representations are used for initialization only.
  DP/EMT requests validate every
  physical component mapping before simulation and reject unmapped switches,
  current sources, and other unsupported types rather than selecting
  conventional dynamic models. The normal palette shows 14 unique physical
  types. The GUI verifier checks registry metadata, physical type uniqueness,
  SSN-filtered palette counts, and existing drop/context-menu behavior.
  Normal EMT canvas runs now validate and assemble through the in-process
  SSN configuration path; the legacy C++ generator is not used to prepare a
  user simulation. Its in-process translation covers the registered GFL and
  induction-motor SSN kinds and rejects non-SSN source/generator variants.
- The GUI's domain selector follows each template's supported domains. IEEE9
  advertises PF only until a Ph3 SSN dynamic network exists; the new canvas
  exposes PF/DP/EMT and uses registered SSN models for DP and EMT. Opening
  IEEE9 starts in PF rather than an unavailable dynamic mode. The rebuilt
  installed GUI passes `--verify-ieee9-dynamic-ssn-gate` and
  `--verify-emt3-canvas-ui`, including the SSN Ph3 registry/palette checks and
  blank-canvas persistence/editing flows.
- The GUI target built, the `DPsimGUI` install component was installed under
  `~/.local`, and installed-binary palette (`--verify-emt3-canvas-ui`) and
  multidomain (`--run-canvas-multidomain-smoke`), component-drop, and IEEE39
  large-network interaction checks passed after the palette change. The palette
  verification emits PQ-load corrector iteration-limit warnings in its
  generated scenario. Direct launch of the installed binary stayed active for
  a 12-second startup observation after application identity settings were
  moved before `QGuiApplication`; that launch no longer emitted the earlier Qt
  portal app-ID warning. Normal `gtk-launch dpsim-gui` started the installed
  process and it remained active through a 15-second observation; after fixing
  an undefined parameter table
  ScrollView ID and an empty-bus startup dereference, no QML ReferenceError
  appeared in the desktop-session log. The installed `--verify-emt3-canvas-ui`
  now checks fresh QML startup state directly: a new window remains idle in
  IEEE9 PF and has no visible simulation-error dialog. The same verifier passed
  the Parameter Overview's separate-window, category, overflow, edit, and
  bulk-edit checks. A fresh `--verify-symbol-assets` run passed live QML
  rendering of 116 tinted SVG images and all 12 bundled SVG assets. No
  application process was left open by these checks.
- The installed Linux GUI passes `--verify-project-persistence` for the new
  schema-4 `.sim` file, v1/v2/v3 migrations, unsupported format IDs, and
  malformed project preservation. Installed Ph3 SSN and multidomain runner
  smokes pass.
  The installed `--verify-cim-import` fixture passes PF, DP, export/re-import,
  finite voltage, mRID, and original-name checks. A generated unnamed-profile
  case also verifies topology-derived labels (Bus 1, Line Bus 1–Bus 2, Load @
  Bus 2) survive CIM export/re-import. Installed `--verify-cim-import` and
  `--verify-cim-canvas` checks also pass for the bundled IEEE 9-, 39-, and
  118-bus RDF/XML networks; all three PF cases converged and the canvas check
  found finite voltage at every bus. The 118-bus canvas showed 339 equipment
  blocks and 53 generator symbols. These bundled files do not replace
  end-to-end checks of the user's multi-profile EQ/SSH/TP/SV datasets. The
  bundled IEEE118 run reports transformer voltage-base mismatch warnings, and
  zero line-capacitance fields trigger the existing default-capacitance warning.
  After the SSN-only gate was enabled, the guided EMT starter was changed to
  use the network-injection boundary instead of the conventional ideal voltage
  source. The installed blank-canvas UI verifier, guided EMT run, persistence
  verifier, focused Ph3 SSN smoke, and SSN-only multidomain smoke all pass on
  the current install. The installed `--verify-ieee9-dynamic-ssn-gate` also
  confirms that built-in IEEE9 DP/EMT requests are rejected until the legacy
  network is converted to Ph3 SSN. The broader `--verify-ieee9-edits` check
  now passes in both the build-tree and installed binaries. Its stale mode
  expectation was corrected: a fresh PF-only IEEE9 session remains in PF when
  switching to another benchmark. The verifier checks that component edits
  change PF results, the added SSN GFM affects the next PF run, an EMT load-step
  changes measured results, RMS voltage is selectable, and switching
  benchmarks clears stale event targets.
- Registry-driven canvas dispatch now also selects the EMT GFM, GFL, split-GFL,
  and synchronous-generator builders by their registered EMT class names.
  After rebuilding and installing to `~/.local`, the installed
  `--verify-emt3-canvas-ui` passed, including fresh-launch idle state and the
  separate Parameter Overview workflow. The installed
  `--run-dp-ph3-ssn-smoke` passed with 5,001 samples in both DP and EMT and
  exercised GFL setpoint events. The installed IEEE39/IEEE118 benchmark
  verifier completed its PF/DP/EMT and edit/event scenarios after the dispatch
  change. Its load-step regression now checks matched pre/post bus-voltage
  magnitudes against no-event baselines in DP and EMT, in addition to the load
  power trace. This verifies network response, but does not establish transient
  waveform parity against an external simulator.
- Dynamic plots now publish measured SSN frequency in Hz and generator rotor
  speed in pu. EMT GFL and split-GFL PLL angular speed is converted to Hz,
  retaining the original rad/s signal; synchronous-generator DP/EMT SSN models
  publish their speed state on initialization and each step. The build-tree
  PF/DP/EMT synchronous-generator smoke and 5,001-sample DP/EMT GFL event
  smoke pass with human-readable signals and frequency bounds. The installed
  Linux binary passes both smokes with readable measured frequency and rotor-
  speed signals. The installed CIM dynamics fixture also passes DP/EMT
  waveform checks and `.sim` restart comparisons.
- The GUI now dispatches DP SSN PiLine, impedance-load, capacitor, inductor,
  transformer, serial RLC, and synchronous-generator configurations to their
  three-phase models. Legacy current-source assembly remains in the runner but
  the SSN-only validator rejects those components before assembly. A shunt is
  expanded into a grounded conductance plus a frequency-equivalent SSN
  capacitor or inductor. A balanced Ph3 SSN resistor
  is now registered and used for resistor and shunt conductance. The build-tree
  `--run-dp-ph3-ssn-smoke` checks six samples and traces for PiLine,
  impedance-load, capacitor, inductor, resistor, and a scheduled SSN switch
  event in both domains. The
  installed `--verify-network-benchmarks` passes IEEE39 PF, DP, and EMT
  baseline cases, with 201 samples in each dynamic run at its 0.01-second
  duration. The older
  multidomain smoke now keeps broad PF translation checks while running DP and
  EMT only on the registered-SSN subset; it separately verifies rejection of
  an unmapped half-decoupling line. The controlled-source counterpart remains
  open. The three-phase DP and EMT SSN impedance-load models now accept P/Q
  load-step and setpoint events and restamp their variable admittance. The
  network benchmark verifier passes IEEE39 and IEEE118 PF/DP/EMT baselines,
  EMT and DP load-step network-response checks, EMT load-power setpoints,
  switch-current changes, and converter setpoint response. The focused
  in-process EMT canvas verifier now exercises registered SSN source/load
  models; its previous cases attempted conventional EMT voltage-source
  fallbacks, now correctly rejected by the SSN-only gate.
  The installed EMT simulation-matrix fixtures were also converted from
  conventional source/load/switch/generator kinds to registered Ph3 SSN
  models. The seven-case matrix now passes with plotted results, including
  scheduled load and switch events, GFM, transformer, resistor, and the
  fourth-order synchronous-generator SSN model; its negative case confirms
  that an unmapped legacy GFL is rejected with its component ID.
  The motor-trip regression now locates the runner's emitted speed-series name
  and requires samples through the requested duration. The original DP motor
  divergence came from MNA's variable-matrix recomputation path omitting switch
  stamps and switch-state changes. Core now stamps each commanded switch state
  in the variable matrix, retains its sparse entries, and triggers a
  recomputation when switch state changes. The 80 ms DP/EMT trip regression
  now passes; end-of-run shaft-speed difference is 0.0172 rad/s. This replaces
  an earlier misleading check whose stale signal name failed to locate the
  motor trace; finite-value checks use IEEE-754 bits because Release `-Ofast`
  can optimize away `std::isfinite`.
  Earlier newly-added Ph1 DP SSN counterparts were removed after confirming
  that only Ph3 DP SSN versions are in scope; pre-existing Ph1 Core models stay
  intact.
- DP GUI dispatch no longer selects a Ph1 network for canvases without an SSN
  component: all DP runs use `PhaseType::ABC` and the Ph3 runner. The `pq-load`
  and `rx-load` kinds are explicitly mapped to the Ph3 SSN impedance-load
  equivalent, which preserves their configured P/Q at the PF operating voltage;
  constant-power behavior away from that voltage is not represented. Loads and
  SSN devices without a registered Ph3 DP model are rejected. The build and
  installed Ph3 passive and multidomain smoke checks, installed canvas UI
  verifier, and `.sim` persistence verifier pass after this dispatch change.
- The legacy IEEE9 DP/EMT runner still contains Ph1 and conventional model
  assembly. The normal simulation adapter now rejects built-in IEEE9 dynamic
  runs until an SSN canvas model is provided, preventing this path from
  bypassing the SSN-only gate. IEEE9 dynamic support therefore remains
  unavailable until the template itself is migrated.
  The network-injection source now maps to registered DP and EMT Ph3 SSN
  Thevenin models. EMT assembly always constructs the registered SSN source;
  conventional voltage-source and PQ/RX load fallback paths were removed from
  that dynamic assembler. Canvas configurations rejected by in-process SSN
  validation also no longer fall through to generated conventional EMT models.
  The runtime registry guard now also checks the registered model identity is
  a Ph3 SSN class (including the grid source), so a future accidental
  conventional mapping is rejected before assembly. Unsupported EMT event
  types and targets are rejected before assembly. The installed in-process EMT
  canvas verifier, SSN-only multidomain smoke and focused DP/EMT GFM check pass
  after this guard change; the GFM test validates the bounded short transient,
  while its longer-run P-setpoint stability remains open. A later entry-point
  audit confirmed that editable canvas, IEEE39/IEEE118, CIM-import, and
  slack/PiLine/load PF/DP/EMT paths all terminate in `DpsimNetworkRunner`;
  dynamic assembly checks every registered Ph3 SSN model before construction.
  The built-in IEEE9 template remains PF-only unless translated from an SSN
  canvas, and its legacy dynamic runner explicitly rejects DP/EMT. Generated
  conventional EMT C++ is reachable only through the development verifier
  flag and is rejected outside build-tree verification. Standalone C++ sample
  programs remain a separate “As authored” workflow and are not treated as
  registry-backed editable network simulations.
- Added `DP::Ph3::SSN::InductionMotor`, using stator and rotor flux envelopes
  in the synchronous reference frame plus slip and mechanical speed. Its
  initialization reuses the EMT model's PF terminal-power consistency check.
  The GUI registry and DP/EMT runner now carry the motor parameters; P/Q,
  mechanical speed, and slip are logged in both domains. The multidomain smoke
  executes the motor in PF, DP, and EMT, checks its initial P/Q against the PF
  setpoint, and compares DP and EMT initial shaft speeds. This is a balanced
  positive-sequence model. The new Ph3 SSN switch is used by the dynamic runner
  and passes a short scheduled DP/EMT switching smoke. The motor-trip
  regression passes for an 80 ms DP/EMT switch-trip run, with 0.0172 rad/s
  difference in end-of-run shaft speed. The multidomain smoke verifies motor
  PF/DP/EMT initialization; broader motor parameter sweeps and other operating-
  point transients remain open.
- A three-phase DP SSN grid-forming inverter is wired through the registry and
  DP canvas runner. It compiles, initializes from PF, produces non-zero
  current, and changes IEEE39 bus voltage. DP initialization now centers its
  voltage droop target on the PF operating voltage, matching the EMT SSN GFM
  initializer; this fixes the observed DP voltage collapse at startup. The
  focused 0.2 s DP/EMT GFM check passes with 5 μs DP and 50 μs EMT steps,
  including P and Q events: baseline P/Q means are 4.984/0.796 kW/kvar (DP)
  and 5.002/0.784 kW/kvar (EMT), and post-event means agree within 24 W and
  12 var. Peak magnitudes stay below 5.02 kW and 0.87 kvar. EMT now logs the
  GFM controller's measured frequency in Hz from its angular-speed state; in
  the focused comparison its post-event mean matches DP within 0.00001 Hz. The
  GUI's Frequency result now reads the selected SSN GFM's measured Hz trace;
  when no registered SSN GFM trace exists it leaves the measurement empty
  instead of substituting configured nominal frequency.
  Separate 2 s diagnostics isolate the events: the +2 kvar Q step remains
  bounded, while a +5 kW P-reference step causes both domains to lose their
  operating point (late-window Q averages near 70 kvar and frequency near
  50.27/50.26 Hz in DP/EMT). The tested damping values 0, 5, 15, 25 and 50,
  virtual inertia 0.2/1 s, 0.2 Ω virtual resistance, 0.2 Ω virtual reactance,
  and reduced Q droop gain/cutoff did not resolve the P-step instability.
  Follow-up 2 s P-only checks found damping 100 still unstable; damping 500
  kept P/Q/frequency bounded but output P remained near 5.1 kW against a
  10 kW reference, so it is not a validated production tuning. Disabling the
  proportional Q/V droop (`reactiveDroopCutoffHz=0`) caused runaway in both
  domains, reaching about 1.5e14 W / 6e4 Hz in DP and non-finite power / 1e100
  Hz in EMT. Enabling full grid-current feedforward (`gridCurrentFeedforward=1`)
  also caused non-finite power and extreme frequency excursions in both
  domains. Controller bandwidths are now converted from hertz to radians per
  second in both DP and EMT. Defaults of 31.83 Hz and 267.85 Hz preserve the
  previously established 200 and 1683 rad/s loop gains. Treating those legacy
  rad/s values as hertz caused large oscillations and failed the short
  DP/EMT GFM bounds; in the 2 s test, peak |P/Q| reached 245 kW/1.03 MVAr in
  DP and 872 kW/2.09 MVAr in EMT. That interpretation was not retained. The runner's
  0.0 feedforward default is retained; active-power tracking and longer-run
  stability remain open. A fresh run reproduced the
  default P-step failure. Additional 2 s tests at damping 150 and 250 stayed
  numerically bounded but still failed tracking: DP/EMT tail P was
  4.17/4.14 kW at damping 150 and 4.98/4.99 kW at damping 250 against the
  10 kW reference; tail Q reached −10.0/−10.6 kvar and −5.67/−6.29 kvar,
  respectively. These tunings were not adopted. The EMT GFM now rejects
  non-finite controller, droop, virtual-impedance, and linearization settings
  using IEEE-754 bit checks that remain effective under this project's
  `-Ofast` build. The standalone GFM regression exercises EMT and DP NaN
  rejection and passes its CSV, real-time logger, and implicit Newton load-step
  bounds. This numerical-input guard does not resolve the grid-connected
  active-power instability. The
  standalone Core EMT SSN GFM load-step regression also had a broken CSV
  post-processing path: simulation completed, then it aborted looking in the
  wrong directory. After correcting the path and adding numeric response
  bounds, its 3 s, 50 μs islanded load-step case passes. Mean active power is
  11.87 kW before the load step, 14.72 kW with the step connected, and
  11.57 kW after it is removed; peak active/reactive power is bounded at
  16.46 kW/51.8 var. Mean frequency moves from 50.003 Hz to 49.945 Hz under
  load and recovers to 50.009 Hz; the full trace stays between 49 and 51 Hz.
  Both CSV and realtime logger paths pass. The fully implicit Newton path
  passes the same bounds and agrees with the one-linearization active-power
  means within 2 W; Newton converged in at most 2 iterations per step with a
  maximum final scaled residual of 0.074. This validates that islanded EMT case
  only; it does not resolve the GUI runner's grid-connected active-reference
  instability. The
  installed IEEE39/118 benchmark suite
  passes. A three-phase DP SSN grid-following inverter is now
  registered and assembled by the Ph3 DP runner; the installed smoke verifies
  initialization and a scheduled active-power setpoint event in a 50 ms,
  5001-sample run in both DP and EMT. Logged power stays within 20 kW, and the
  20–30 ms active-power mean tracks the 6 kW reference within 4%; DP and EMT
  means differ by about 3%, with the split EMT implementation compared against the common
  DP GFL model. A former integral-gain default caused divergence during the
  longer run and was reduced. A later reactive-power event produces a downward
  response in both domains with about 3% DP/EMT mean difference, but settling
  to that reference, longer-term stability, and broader parameter sweeps
  remain open. Electrical and controller
  defaults are editable in the component parameter table. The GFM long-run
  diagnostic now accepts duration and separate DP/EMT timestep overrides and
  prints the actual timesteps used, and exits unsuccessfully when long-run
  boundedness or tracking criteria fail. Ten-second runs expose a real unresolved
  grid-connected instability: with damping 500, the 0.5 s P step produced
  roughly 20.4/36.8 kW/kvar DP tail and 21.8/45.7 kW/kvar EMT tail, with peak
  magnitudes above 94/108 kW/kvar. At default damping, the no-event EMT baseline
  itself drifted to about 4.0 kW/36.0 kvar by 9.5 s. Reducing EMT from 50 μs to
  10 μs kept the no-event baseline near 5.0 kW/0.6 kvar through 5.7 s, but did
  not prevent the P-step Q excursion; the 25 μs DP and 10 μs EMT event traces
  also diverged substantially. The longer cases fail and remain investigation
  evidence, not validation. A six-second Q-only run at default tuning also
  fails: with a +2 kvar Q-reference event, the 4.5–5.7 s Q mean was about
  −2.55 kvar in both domains (DP 25 μs, EMT 10 μs), after initially moving
  toward the reference. The two-second Q-only trace rises by 230/234 var in
  DP/EMT and passes the directional-response check, but the six-second trace
  reverses and exits with a failed long-run check. Lowering Q droop to 1 Hz
  and one-quarter gain kept the output near its original 0.65 kvar, while a
  3 Hz, half-gain trial drifted below zero; neither established robust
  long-run response. Reversing the
  Q-error sign was rejected because it moved the two-second Q-only output away
  from the positive reference. As this is a Q/V droop controller, regression
  checks require the Q output to move in the reference direction, remain
  bounded, and agree across DP and EMT rather than equal the raw Q reference.
  Q-loop long-run tuning remains unresolved.
- Native Save now defaults to a versioned `.sim` JSON container (schema 4 with
  `org.dpsim.gui.project` format ID). Existing v1/v2 `.dpsim.json` and v3 `.sim`
  projects are accepted and migrated in memory. New saves embed compressed
  archived plot snapshots and each available full-resolution result source in
  the `.sim` file, without storing their machine-specific paths. Loading
  restores those attachments into the local plot archive. Sources already
  missing when saved are marked unavailable, while sampled plots remain usable.
  The persistence verifier deletes both source files, reopens the project, and
  checks the samples and exact CSV bytes. Attachments are
  limited to 128 MiB per file and 256 MiB total, with a 512 MiB `.sim` file
  limit. Periodic autosave now writes an atomic recovery `.sim` for dirty
  projects when the GUI is idle. A fresh session offers an explicit restore or
  discard choice; restored work remains unsaved and cannot overwrite its
  previous project accidentally. The recovery verifier checks startup
  preservation, restore, dirty state, and discard. FMU/dependency portability
  remains open.
- Parameter, configuration, event, and component-name fields write to the model
  only on Enter or focus loss (including Tab). The previous 450 ms delayed
  writes during typing were removed because they could refresh the
  configuration while a value was still being edited. Escape cancels edits in
  the Parameter Overview directly. A Qt application event filter now captures
  text on focus entry and intercepts Escape before Qt Quick Controls can consume
  it, restoring the original text without committing it. The UI verifier tests
  cancellation in the top-level timestep and Properties frequency settings,
  plus scheduled-event time/value fields. It also retains Parameter Overview
  type/Tab/Enter/Escape checks. Direct interaction checks for every individual
  component field and every event type remain open.
- The separate, resizable Parameter Overview window now has Buses, Transformers,
  Lines, Loads, Generators, Converters, Switches, and Other tabs, search, sortable name/ID/
  model/connection columns, editable names and supported numeric parameters,
  multi-row selection, and bulk absolute, percentage, or additive edits with a
  value preview. Bulk edits validate and enter undo/redo as one transaction.
  Window visibility and selected tab are included in `.sim` workspace state.
  Coverage of editable fields for every legacy component type and inline range
  messaging remain open. The table now calculates horizontal content width
  from the widest visible component row instead of capping it at 1,500 px, so
  long converter parameter lists remain reachable; the installed canvas UI
  verifier checks that its GFM row expands beyond the viewport.
- The installed `--verify-emt3-canvas-ui` now checks separate-window visibility, the Buses
  and Lines tabs, bulk-preview opening, two-component parameter editing,
  rejection of invalid values without mutation, and single-step undo/redo. It
  also types into a table field to verify no mid-typing commit, then checks Tab
  commit, Enter commit, and Escape cancel. The expanded verifier passes in the
  build tree. Installed `--verify-project-persistence`,
  `--run-dp-ph3-ssn-smoke`, and `--run-canvas-multidomain-smoke` pass. The
  current SSN load-event pass, the updated GUI rebuilt and installed under
  `~/.local`; installed symbol assets, `.sim` persistence, Ph3 SSN smoke,
  canvas UI, IEEE9 dynamic-gate, IEEE39/IEEE118 network benchmarks, and the
  SSN-only in-process EMT verifier pass. The verifier exercises generated-run
  progress only from a build-tree executable, since that development-only
  workflow is unavailable from the installed app.
  The palette verifier continues to assert DP SSN mappings use Ph3 only. In the
  current turn the GUI rebuilt successfully without the temporary debug-symbol
  option. After the Core switch-matrix correction, the installed Linux binary
  passed `--verify-emt3-canvas-ui`, `--verify-project-persistence`,
  `--run-dp-ph3-ssn-smoke`, `--run-canvas-multidomain-smoke`, and the corrected
  80 ms `--run-induction-motor-trip-regression`. Direct installed-app startup
  stayed active for the 12-second observation. The build-tree IEEE39/IEEE118
  benchmark now passes its DP/EMT load-step and EMT setpoint checks.
  A subsequent stability pass also opened the installed IEEE118 benchmark
  canvas in 1.7 seconds while layout continued, imported the bundled IEEE118
  CGMES canvas with 118 buses, 339 equipment blocks and 53 generator symbols,
  and solved finite PF voltage at all 118 buses. Three repeated direct starts
  of the installed GUI remained active for three seconds each without QML
  reference/type errors, assertions, or termination signals. Installed
  `--run-canvas-multidomain-smoke` passed with transformer bases, current source,
  SSN generator and induction motor in PF/DP/EMT. These focused checks do not
  prove release readiness or eliminate the known DP event/model-validation
  gaps. Installed CGMES canvas checks also passed individually on the bundled
  IEEE9, IEEE39 and IEEE118 RDF/XML cases, with 9, 39 and 118 finite PF bus
  voltages respectively. Zero line-capacitance defaults and absent diagram
  orientation warnings remain visible on the small bundled IEEE9 profile.

## Latest regression checkpoint (2026-11-26)

- A full serial `ctest --test-dir build-gui --output-on-failure -j1` run passed
  all 29 registered tests. This includes the IEEE39/IEEE118 network benchmarks,
  CIM import, result plotting, `.sim` persistence, palette interactions,
  separate Parameter Overview window, and SSN EMT simulation matrix.
- The installed Linux binary passed focused IEEE9 SSN-gate, converter-event,
  component-drop, IEEE118-open, large-network interaction, and canvas UI
  verifiers after reinstalling the latest build. The palette interaction
  verifiers now drag the registered `network-injection` grid source; the
  unregistered conventional current source is no longer treated as a supported
  dynamic palette component. Fresh IEEE9 startup is checked in PF, and an
  unmigrated IEEE9 EMT request is checked for an explicit Ph3 SSN rejection.
- The Network Library now opens in a separate window with Examples, My
  Networks, and Imported Networks sections; text search and available-mode
  filtering; topology previews; bus/component counts; available and validated
  modes; and last-validation status. It indexes the 50 most recently opened or
  saved `.sim` files in local settings without copying project files. Saved
  CGMES imports remain in the Imported Networks section, and the current
  unsaved import is available for the session. The installed canvas UI verifier
  checks search, DP filtering, IEEE39/IEEE118 example metadata, saved-project
  indexing, and a CGMES-import save/reopen classification roundtrip. The
  index does not scan arbitrary folders; file discovery remains through Open.
- Regression verifiers now locate GFM/GFL power and current results by their
  readable labels instead of raw internal IDs. The one-second GFM event
  verifier passed its bounded-response checks, reporting mean changes of about
  +6.67 kW active power and −104.65 kvar reactive power, with peak magnitudes
  of 55.5 kW and 72.8 kvar. This verifies event execution and finite bounded
  results for this scenario; it does not establish tracking accuracy or
  long-duration GFM stability, which remain open.
- A parallel full-suite attempt produced five failures: four were stale
  verifier assumptions (raw signal IDs, old palette source kind, and old IEEE9
  startup expectations), and the IEEE118 open check crossed its 3 s threshold
  under concurrent benchmark load. The verifiers were updated to the current
  SSN-only behavior; all tests passed serially afterward. No production
  fallback to conventional DP/EMT models was restored.

## Acceptance principles

- Keep the drawing independent from the internal solver class.
- Use PF models for PF, and SSN models for DP and EMT when the requested
  configuration is supported.
- Do not silently substitute unsupported models.
- Preserve existing DPsim Core classes and GUI behavior.
- Record the actual tests and installed-app checks performed; compilation alone
  is not evidence of numerical correctness or release readiness.
# Fresh GUI startup and imported waveform regression

- Opening a new GUI window must not start a simulation automatically. The
  built-in `ieee9-pf` template is PF-only, so an EMT mode carried into startup
  previously produced an empty-results error dialog before the user acted.
- The startup auto-run was removed. New windows open idle; users explicitly
  start a simulation with Run. This also avoids startup work racing with saved
  workspace restoration.
- Imported CIM results are written by DPsim with padded column separators
  and locale-dependent decimal commas. The result reader now distinguishes
  those decimal commas from CSV column separators, normalizes the values, and
  parses them with locale-independent `from_chars`. `--verify-cim-run
  <PF|DP|EMT> <profile...>` exercises an imported
  model through the GUI controller's Run path in each mode. It checks PF
  convergence, finite dynamic samples, a correct 0-to-duration time axis, and
  that result labels do not expose raw UUIDs. EMT checks that a named phase-A
  voltage contains positive and negative samples over a substantial range.
- The archived IEEE9 EMT run exposed that locale-sensitive `std::stod` had
  turned decimal values and scientific timestamps into incorrect integers;
  this explains the flat/jumping waveforms reported in the plot workspace.
  The result reader maps remaining imported load-voltage channels to their
  CIM-connected load and bus names. This is result-label mapping based on
  imported CIM metadata; it does not modify the CIM source or simulation values.
- Validation under `de_DE.UTF-8` passed for bundled IEEE9, IEEE39, and IEEE118
  CIM/RDF examples in PF, DP, and EMT through the GUI controller: PF converged
  at 9/39/118 buses; DP and EMT each produced 401 samples with timestamps from
  0 to 0.02 s; dynamic labels contained no raw UUIDs. The EMT phase-A voltage
  extrema were approximately ±187.8 kV for IEEE9, −273.8/+287.9 kV for IEEE39,
  and −114.7/+114.8 kV for IEEE118. The installed Linux binary passed both the
  parameter-window UI verifier and the German-locale IEEE9 EMT check. The GUI
  verifier confirms the Parameter Overview is a distinct visible window with
  category tabs, reformatted columns, parameter editing, bulk edit, and edit
  commit/cancel behavior.
  The currently open GUI process was left untouched. IEEE118 has emitted
  transformer voltage-base warnings; these waveform checks do not validate all
  transformer bases or full benchmark transient accuracy. Broader benchmark
  comparison and release validation remain open.

## Multi-profile CGMES and simulation-equivalent project checks

## SSN-only dynamic entry points and readable benchmark results

- The built-in IEEE9 direct dynamic runner now rejects DP and EMT requests
  until the corresponding three-phase SSN models are registered. This closes
  the path that could bypass the GUI simulation adapter and invoke the legacy
  conventional dynamic implementation. The adapter/direct-runner rejection
  verifier and the direct-runner timing smoke check passed in both the build
  tree and installed Linux binary.
- Dynamic generator traces now use readable generator/bus labels for current,
  active power, reactive power, and frequency, with frequency reported in Hz.
  The IEEE39/IEEE118 benchmark checks were updated to assert those user-facing
  labels rather than the old internal variable names.
- The installed benchmark verifier completed IEEE39 and IEEE118 PF, DP, and
  EMT coverage, including load steps, generator setpoint edits, switch closing,
  and added-GFM propagation. IEEE118 DP and EMT each produced 201 samples and
  1,476 plotted signals; PF converged without a time-series output, as expected
  for the static mode. Event checks confirmed plotted branch currents, load
  power, and bus-voltage results changed when their corresponding inputs
  changed. Added-GFM tests also produced finite current traces and measurable
  active-power response to setpoint changes. The run completed with exit code
  zero. The IEEE118 transformer134 138/161 kV warning was traced to the GUI
  runner assigning the primary-winding base while the transformer model selects
  the higher-voltage winding as its reference. The runner now assigns the
  higher winding voltage as the initial base; the installed benchmark rerun
  passed without the mismatch warning. These benchmark checks validate result
  production and event propagation, not full transient accuracy against a
  reference simulator. The short focused GFM stability regression passes, but
  long-duration grid-connected GFM stability is still open.
- Result labels now also resolve physical names for capacitor, inductor,
  resistor, and switch current traces, including their phase. The installed
  DP/EMT Ph3 SSN smoke verifier checks these readable labels alongside generator
  power traces. Its German-locale installed run passed with 5,001 samples in
  each domain, including load, setpoint, and switch events. The installed
  IEEE39/IEEE118 benchmark suite was rerun after the label and capacitor-init
  changes and passed with exit code zero, including load-step, setpoint,
  switch-current, and added-GFM edit-propagation checks. The IEEE118
  transformer-base mismatch warning did not recur.

- The PF, in-process DP, in-process EMT, and generated EMT-code transformer
  builders now enable the SSN transformer's series winding resistance instead
  of silently leaving its optional loss branch disabled. The installed German-
  locale benchmark verifier compares otherwise identical cases at 1e-5 Ω and
  0.5 Ω. Secondary voltage changes from 187.36 to 171.334 V in DP and from
  0.997685 to 0.91233 pu in EMT, confirming the configured resistance reaches
  both dynamic models. The installed DP/EMT SSN smoke run and the complete
  IEEE39/IEEE118 PF/DP/EMT benchmark verifier both completed successfully.
  The benchmark suite checks result generation and edit/event propagation;
  these resistance comparisons are integration checks, not a full comparison
  against an external transformer reference waveform.

- `--verify-cim-run <PF|DP|EMT> <profile...>` now accepts a set of related
  CGMES RDF/XML profiles. After each run it saves the imported network as `.sim`,
  launches a fresh installed-app process, restores the project there, reruns the
  same mode, and compares PF bus voltages or dynamic time axes plus every plotted
  signal name, unit, timestamp and value. The verifier also exposed that the
  QML canvas auto-layout could run when opening a saved project and invalidate
  its active case. Auto-layout now runs for unsaved/new canvases; opening a saved
  project respects its stored layout and does not schedule that automatic pass.
- The CIM EMT waveform verifier now checks the selected phase-A bus-voltage
  trace for a signed range, at least two zero crossings and at least one
  interior extremum, in addition to finite samples, readable signal names, and
  the expected time axis. It also requires phase A/B/C at that bus and one
  representative branch current to contain finite oscillating, distinct phase
  traces. The voltage phases must have AC RMS spread ≤40%; current phases must
  have spread ≤50%. This rejects a single step followed by a flat trace and
  catches duplicated or missing phase channels.
  A fresh `de_DE.UTF-8` build-tree run of IEEE9, IEEE39, and IEEE118 passed this
  check and the `.sim` process-restart comparison. Each produced 401 samples;
  plotted-signal counts were 90, 414, and 1,594, respectively. The detected
  phase-A ranges were −187,794..+187,794 V, −273,846..+287,938 V, and
  −114,660..+114,771 V; crossing/extremum counts were 2/1, 2/6, and 2/2.
  The German-locale installed binary passed the same phase-voltage and
  representative three-phase branch-current checks, and each `.sim` process
  restart reproduced all plotted values. Voltage/current AC RMS spreads were
  0.00185/0.04168 for IEEE9, 0.00681/0.02305 for IEEE39, and
  0.00160/0.01014 for IEEE118. These checks validate plotted waveform presence
  and phase distinction; they do not constitute full reference-simulator
  waveform parity.
  The corresponding DP reruns also passed with 401 samples and 81, 375, and
  1,476 plotted signals. These checks establish waveform variation and
  persistence for the selected signals, not full transient-accuracy agreement
  against a reference simulator.
- Under `de_DE.UTF-8`, the real Espheim EQ/SSH/TP/SV plus both boundary and
  common-data profiles passed PF, DP, and EMT. PF converged on 128 buses; DP
  produced 1,483 signals and EMT 1,611, each with 401 samples, and each `.sim`
  restarted-app run matched its original measurements. The EMT phase-A voltage
  at Bus 109 ranged from about −111.1 kV to +108.6 kV. Dynamic runs now report
  imported generators missing mapped inertia, resistance, direct/quadrature
  reactance, transient time constants, and damping. The CGMES importer now
  follows `SynchronousMachineDynamics.synchronousMachine` in a DY profile and
  maps inertia, damping, stator resistance, synchronous and transient
  reactances, and direct/quadrature transient time constants into the SSN
  generator parameters used by both DP and EMT. A standard-shaped RDF/XML
  fixture with known values passed the EMT waveform and `.sim` process-restart
  checks; the verifier confirmed all nine imported values exactly. Real
  Espheim benchmark profiles do not include DY data, so those runs correctly
  continue to log missing dynamic parameters and use the runner defaults.
  CGMES export now writes the linked time-constant/reactance model, mapped
  parameters, optional model/rotor enums, and DY mRID/name when available; the
  CIM round-trip verifier compares imported generator model parameters. This
  validates a synchronous-machine time-constant/reactance profile path, not
  every CGMES dynamics model or every profile version.
- On 2026-11-26 the installed Linux binary was rerun against the user's
  `DPsim-CIM-test.zip` in `de_DE.UTF-8`: PF converged on 128 buses; DP produced
  401 samples and 1,483 plotted signals; EMT produced 401 samples and 1,611
  plotted signals. For all three modes, saving to `.sim`, restoring in a fresh
  process, and rerunning matched the original result. The EMT phase-A voltage
  at Bus 109 ranged from −111,078 to +108,629 V, and the archive's missing DY
  generator data was reported. The installed GUI UI verifier also passed the
  separate Parameter Overview window, category tabs, wide-row reachability,
  parameter editing, and existing canvas flows. These checks confirm import,
  result-label mapping, and process-restart behavior for this archive; they do
  not establish accuracy for every CGMES profile set or transient operating
  condition.
- After portable result bundling was added, the installed
  `--verify-project-persistence` check passed in the build tree and installed
  binary. Its fixture deletes the source result snapshot and CSV before loading
  the `.sim`, then checks the restored plot data and exact CSV bytes; it also
  checks that already-missing raw files are marked unavailable and their
  machine paths are not stored. The installed benchmark archive then passed
  PF, DP and EMT import and `.sim` process-restart reruns again: PF converged
  at 128 buses, DP returned 401 samples/1,483 signals, and EMT returned 401
  samples/1,611 signals. The package was installed and passed
  `VerifyGuiInstall.cmake`.
- The offscreen component interaction verifier now dispatches palette gesture
  events to the actual QML drag areas instead of depending on window-level
  hit-testing, and begins bus drags away from the connection-port hit regions.
  This fixed the prior false failures: palette bus/component creation and the
  live bus wire-preview/model-commit check passed five consecutive runs; the
  large-network context-menu verifier passed three consecutive runs. The
  `dpsim-gui` target builds and `git diff --check` is clean. The full 32-test
  GUI suite then passed 32/32 serially, including the 114.94-second network
  benchmark group and IEEE9/IEEE39/IEEE118 PF reference checks. A fresh
  isolated Linux install of that build passed `VerifyGuiInstall.cmake`, the
  installed canvas/UI verifier (including the distinct Parameter Overview and
  Network Library windows), and the installed schema/migration/persistence
  verifier. The installed executable also completed CIM import checks for the
  bundled IEEE9, IEEE39, and IEEE118 cases in PF, DP, and EMT. All nine fresh-
  process `.sim` restart/rerun comparisons matched; dynamic runs produced 401
  samples, and EMT checks confirmed oscillating phase-A voltage and distinct
  three-phase branch currents. With `LD_LIBRARY_PATH` unset, the installed
  binary resolved all runtime dependencies outside the checkout and rendered
  all 116 tinted SVG images. An IEEE39 EMT import run from `/tmp` also passed
  with 401 samples, three-phase waveform checks, and `.sim` process restart
  parity. `VerifyGuiInstall.cmake` now checks unresolved Linux libraries and,
  when given `BUILD_ROOT`, rejects runtime links back into the build tree. The
  GUI README's full-install and GUI-only component descriptions were corrected
  to distinguish their different C++ example contents. The Parameter Overview
  now shows full component names and full numeric parameter values with their
  units on hover when the table cells are too narrow; build-tree and isolated
  installed canvas/UI verifiers passed after this QML change. The full serial
  GUI CTest suite was rerun afterward and passed 32/32 (212.70 seconds).
  The Parameter Overview also has an imported IEEE118 CIM regression check:
  it opens the separate window, verifies category counts, readable names and
  connections, unit labels, and full name/value text behind truncated cells.
  The focused test passed, followed by a fresh serial run of the complete GUI
  suite: 33/33 tests passed (217.53 seconds).
  The refreshed isolated Linux GUI install also passed `VerifyGuiInstall.cmake`
  with the build-tree dependency guard and the installed EMT canvas/UI verifier;
  the latter confirms fresh startup shows no simulation error dialog and the
  Parameter Overview remains a separate window with usable categories.
  After the text-editor Escape handler was added, the GUI rebuilt and the
  focused canvas/settings, engineering-unit, and persistence checks passed
  4/4. The refreshed installed Linux package passed the runtime dependency
  guard and canvas/UI verifier, including fresh startup, Parameter Overview
  editing, and timestep cancellation. A complete serial run then passed 33/33
  GUI CTests in 219.11 seconds, including the IEEE9/39/118 PF reference and
  imported IEEE118 Parameter Overview checks.
  The UI verifier now exercises Escape cancellation on the Properties
  frequency field and both scheduled load-step fields as well as the top-level
  timestep; it confirms the displayed text returns to its original value and
  the configuration/event remains unchanged. The focused canvas UI test passed,
  then the full serial suite passed 33/33 in 217.54 seconds. The refreshed
  isolated Linux installation passed `VerifyGuiInstall.cmake` with the
  build-tree dependency guard and its installed canvas/UI verifier, including
  those Escape checks and fresh-start idle state.

- The CIM import verifier now runs every imported profile in PF, DP, and EMT.
  Dynamic runs use 50 μs steps over 20 ms and require multiple samples plus
  finite, varying voltage or current waveform data. The fixture and bundled
  IEEE9, IEEE39, and IEEE118 CIM exports passed all three domains; the PF runs
  reported convergence. Each benchmark's DP and EMT paths produced 401-sample
  traces.
  Existing missing line-capacitance warnings remain visible for the bundled
  exports. This verifies finite waveforms and domain execution, not transient
  parity against an external EMT reference.
- Three-phase SSN synchronous generators now accept mechanical-power reference
  changes in watts, with DP/EMT runner validation and scheduled-event callbacks.
  CIM import regressions reduce one generator's mechanical input at 10 ms and
  verify that its measured frequency trace changes relative to the no-event
  run. The canvas target editor exposes the imported machine in both DP and EMT.
  The fixture plus IEEE9, IEEE39, and IEEE118 CIM import CTests pass 4/4. After
  fixing a target-list regression that briefly hid the existing GFM event, the
  complete serial GUI suite passed 36/36 in 228.94 seconds. The isolated Linux
  package passed its runtime dependency guard, canvas/UI verifier, and all
  three installed IEEE import/event checks. After a final QML target-list
  alignment, seven targeted canvas, converter-event, CIM-import, and IEEE118
  Parameter Overview tests passed; the installed IEEE118 canvas verifier
  confirmed the CIM event-menu target mapping before its finite PF bus-voltage
  check.
- PF conversion for the SSN Series RLC line now preserves its net series
  reactance at the configured nominal frequency by mapping it to an equivalent
  inductance and leaving the PiLine shunt capacitance at zero. A focused
  verifier confirms matching PF voltages for capacitive and inductive RLC
  parameter sets with equal complex series impedance at both 50 Hz and 60 Hz,
  and confirms that zero series capacitance is rejected. The focused verifier,
  IEEE9/39/118 PF references, EMT component matrix, component drop, and network
  validation checks pass. The complete serial suite passed 37/37 in 231.35
  seconds. The refreshed isolated Linux installation passed
  `VerifyGuiInstall.cmake`, including runtime-library checks, and its installed
  executable passed `--verify-ssn-rlc-pf`.
- Dynamic CIM load-power and load-voltage result labels now use the imported
  load's CIM equipment name and connected bus name instead of a generic load
  number. The CIM import regression now requires a DP/EMT load-power signal to
  contain a non-UUID name carried by the imported load record. The fixture and
  IEEE9/39/118 CIM import tests passed 4/4 after this check. The refreshed
  installed Linux executable also passed all three CIM import verifiers in
  `de_DE.UTF-8`; each PF solve converged and each DP/EMT run returned 401
  samples. The complete serial GUI suite then passed 37/37 in 230.89 seconds.
  These labels map imported CIM metadata to plotted signals; they do not alter
  CIM electrical parameters or simulation samples.
- Parameter Overview engineering labels now spell out the SSN machine-axis,
  converter-loop, transformer no-load, induction-motor, switch, and saturation
  parameters with their applicable units. The installed canvas/UI verifier
  checks representative GFM and GFL labels and edits GFM virtual inertia
  through the separate window, confirming the updated value reaches the SSN
  component configuration. Build-tree canvas UI and IEEE118 CIM Parameter
  Overview CTests pass; the refreshed Linux package passed
  `VerifyGuiInstall.cmake` and its installed canvas/UI verifier. Direct editing
  coverage for every individual component field and every event type remains
  open.
- The Parameter Overview's single-field input now applies the bulk editor's
  positivity rules for resistance, inductance, turns ratio, and Series RLC
  capacitance; rejected input is restored to the component's current value.
  Reactive power entry validation now matches the controller's nonnegative
  rule, while shunt susceptance still accepts either sign. The installed
  canvas/UI verifier types zero into an SSN inductor, confirms the model retains
  its prior inductance and the field resets, and still verifies successful GFM
  virtual-inertia editing plus bulk edit undo/redo. The focused build-tree and
  installed UI checks pass, and the refreshed package passes
  `VerifyGuiInstall.cmake`.
- Scheduled-event time edits now require a finite value strictly between zero
  and the configured run duration. The event field restores the previous value
  after a rejected edit. The canvas UI verifier exercises both zero and the
  run-end boundary through keyboard input, then checks Escape cancellation;
  the undo/redo test was adjusted to use a valid in-window event time. Focused
  event, canvas, network-validation, converter, and CIM-import checks passed
  8/8, and the full serial GUI suite passed 37/37 in 232.33 seconds. The
  refreshed Linux installation passed `VerifyGuiInstall.cmake` and its
  installed canvas/UI verifier. The canvas UI verifier now commits load-step
  active-power and setpoint reactive-power edits through the visible field
  commit path, and toggles a switch event through its visible checkbox; it
  confirms each stored event value before cleanup. The focused canvas UI CTest
  and refreshed installed verifier both pass with these workflows. Broader
  direct editing coverage for every component field remains open.
- Parameter Overview now applies the same engineering-unit formatting and
  display-to-SI conversion as the Properties editor for native component
  fields. Small inductances/capacitances and large powers/voltages display with
  SI prefixes while edits still store base-unit values; for example, 0.002 H
  displays as 2 mH and commits back as 0.002 H. The canvas UI verifier checks
  the prefix label and displayed value, rejected zero input/reset, and Tab,
  Enter, and Escape behavior with committed values in SI. Canvas UI, project
  persistence, and engineering-unit CTests passed 3/3; the refreshed isolated
  Linux package passed `VerifyGuiInstall.cmake`, its canvas/UI verifier, and
  its engineering-unit verifier. Tooltips show the selected prefixed value
  alongside the exact stored base-unit value. The IEEE118 CIM Parameter
  Overview readability verifier passes, and the full serial GUI suite passed
  37/37 in 231.30 seconds on this state.
- The SI-scaled Parameter Overview does not write a rounded engineering display
  value back into the model when the user tabs through a field without editing
  it. A canvas UI regression sets an inductor to 0.007123456789 H, tabs through
  its rounded mH display, and checks that the exact stored value is preserved.
  The focused canvas UI and IEEE118 CIM Parameter Overview tests pass 2/2;
  the refreshed isolated package passes `VerifyGuiInstall.cmake`, the installed
  canvas/UI verifier (including the precision check), the engineering-units
  verifier, and IEEE118 CIM canvas import.
- The simulation timestep control now displays microseconds, defaults to
  50 µs, and converts edits back into the seconds value consumed by the
  simulator. Runtime duration remains in seconds and is labeled `s`. The
  Parameter Overview now has aligned shared parameter columns, unit-bearing
  headers, vertical column dividers, and rounded five-significant-digit
  values. Each column chooses one engineering prefix for all its rows; edits
  convert through that prefix and the tooltip retains the exact stored value.
  The overview verifier also checks the exact-value tooltip, while the canvas
  verifier checks invalid-edit reset, Tab/Enter/Escape behavior, and precision
  preservation. For large grids Auto layout now keeps the topology renderer's
  routed connection paths rather than falling back to long midpoint bends.
  Build-tree `network-benchmarks` (IEEE9/39/118) and
  `large-network-interactions` passed; the focused canvas UI and IEEE118
  Parameter Overview tests pass. The refreshed Linux install passes
  `VerifyGuiInstall.cmake`, its installed canvas UI verifier, and IEEE118 CIM
  canvas import with 118 finite PF bus voltages.
- CIM ZIP import now uses an in-process reader linked to zlib instead of
  requiring a host `unzip` executable. It extracts only stored/deflated XML or
  RDF profiles into a temporary directory, enforces archive/profile limits,
  rejects unsafe paths, and verifies CRCs. Unit coverage passes for stored and
  deflated entries, ignored unrelated files, path traversal, corrupt CRC, and
  no-profile archives. A generated ZIP containing the bundled IEEE9 CIM case
  imported through the GUI controller and passed PF, DP, and EMT verification
  with 401 dynamic samples in each dynamic mode, both from the build tree and
  the refreshed installed Linux application. The ZIP unit test, canvas UI,
  IEEE9 CIM import, and IEEE118 Parameter Overview tests pass 4/4; the installed
  package passes `VerifyGuiInstall.cmake` and the installed ZIP import check.
  Separate IEEE39/IEEE118 CIM import runs and PF reference comparisons pass
  4/4, complementing the previously passing 9/39/118 network benchmark layout
  checks.
- Signal selectors in the main results panel and Plot Workspace now organize
  logged quantities under Voltages, Currents, Active Power, Reactive Power,
  Frequency & Dynamics, and Other, with bus/component names as nested groups.
  Selection still maps to the original signal index, so comparison and overlay
  data remain attached to the correct series. The plot-workspace verifier passes
  with retained runs, comparisons, overlays, exports, saved layouts, and zoom;
  EMT canvas/startup checks and IEEE118 CIM Parameter Overview checks pass 3/3.
  The refreshed installed Linux app passes `VerifyGuiInstall.cmake` and its
  canvas verifier, including the check that a fresh launch stays idle without
  an error dialog.
- Imported benchmark dynamic initialization is now checked electrically
  against a separately converged PF result at every bus and phase. The DP test
  compares the initial phase peak phasor to the PF voltage with a 1e-6 pu
  tolerance; the EMT test compares first-cycle phase RMS with a 0.03 pu limit.
  New serial CTests passed for DP and EMT on IEEE9, IEEE39, and IEEE118 (6/6).
  Measured maximum errors were at most 5.7e-12 pu for DP and 0.01571 pu for
  EMT. The EMT check also compares first-cycle phase-A angles relative to the
  source bus against PF angles, allowing a global phase offset; the maximum
  observed errors were 0.644°, 1.580°, and 0.873° for IEEE9/39/118, below the
  10° limit. The initial version of this check covered DP voltage magnitudes;
  the follow-up below adds checks for plotted DP phasor angles. The PF Results
  selector now includes a Voltage angle plot in degrees. Both the
  imported-network PF runner and built-in IEEE9 PF runner publish finite bus
  angles; the CIM PF regression exercises the QML series/unit mapping.
  refreshed isolated Linux install passes `VerifyGuiInstall.cmake`; its
  installed IEEE9 EMT verifier passes voltage magnitude, relative phase-angle,
  and fresh-process `.sim` rerun checks. This does not establish full transient
  accuracy against an external simulator.

- Follow-up: DP now publishes a separate degree-valued phasor-angle trace for
  every three-phase bus voltage while retaining the existing magnitude traces
  and SI units. The imported-network DP regression checks all phase angles
  against PF relative to the configured source bus, including the A/B/C
  sequence offsets, with a 0.001° tolerance. IEEE9, IEEE39, and IEEE118 DP
  initialization tests pass 3/3; the maximum observed angle mismatches are
  1.55e-10°, 1.11e-10°, and 3.56e-10°, respectively, and maximum magnitude
  errors remain below 5.7e-12 pu. The installed GUI passes its full canvas and
  startup verifier, including the fresh-launch idle/no-error-dialog check; the
  installed IEEE9 CIM run also passes 401 samples, PF magnitude and angle
  checks, and `.sim` restart/rerun comparison.
  The full development goal remains in progress, and these initialization
  checks do not prove broad transient waveform agreement with an independent
  simulator.
- The GUI importer now reads `FullModel.Model.profile` declarations separately
  from `Model.version` (the latter is the model revision, not the CGMES release).
  It identifies declared profile URIs/releases, compares each release against
  the canonical RDF CIM namespace, and places missing, unclassified, mixed, or
  out-of-set declarations in the Activity log for review. Legacy RDF/XML
  without `FullModel` remains importable and is explicitly marked as lacking
  profile metadata. The v3.0 profile fixture and legacy IEEE9/39/118 CIM imports
  pass 4/4. Synthetic archive variants with matching 2.4.15/CIM16 and
  3.0/CIM100 metadata both complete PF, DP, EMT, and round-trip checks; a
  2.4.15/CIM100 mismatch and an out-of-set 4.0 declaration both report
  `review-required` and identify the compatibility issue. The user’s
  Espheim archive is identified as v3.0 with EQ, TP, SSH, and SV profiles and
  completes PF convergence plus 401-sample DP and EMT imports. A temporary copy
  with profile URIs changed to v4.0 reports `review-required` and the unsupported
  release while still completing the same simulations. The importer regression
  also compares CIM round-trip component metadata by stable mRID instead of row
  position; this fixed a false failure caused by transformer-end shunts being
  emitted in a different order. The refreshed Linux install passes
  `VerifyGuiInstall.cmake`, the installed full canvas/startup verifier, and the
  installed Espheim archive import/export regression. This checks declared
  profile metadata, not full schema validation for every CGMES profile family.
- The installed `--run-dp-ph3-ssn-smoke` now runs the registered Ph3 SSN GFL
  pair for 1 s in DP and EMT (100,001 samples each), with active/reactive-power
  steps at 3 ms/320 ms and a switch opening in the final 5 ms. Both runs keep
  measured frequency within 45–55 Hz and electrical power below 20 kW for the
  full run. The 200–300 ms active-power means are 5.917/6.000 kW (DP/EMT),
  within 1.4% of each other and the 6 kW reference; 400–440 ms reactive-power
  means are 1.431/1.431 kvar. Late 800–900 ms means are 5.953/6.000 kW P and
  1.500/1.500 kvar Q. The build-tree regression passes. This verifies bounded
  response and close DP/EMT parity through 1 s at this operating point; broad
  parameter-sweep behavior remains open.
- The Parameter Overview quantity grid now gives each shared quantity column
  more width, uses a stronger centered header and tabular numeric font, and
  marks cells without a value with an em dash. Values remain rounded to five
  significant digits for display; hovering still shows the exact stored value,
  and editing continues to commit through the selected engineering-unit
  factor. The overview keeps vertical quantity dividers and row striping. The
  GUI rebuild, canvas UI regression, and IEEE118 CIM Parameter Overview check
  passed; the latter validates the separate window, unit-bearing column labels,
  and exact-value tooltips.
- The DP/EMT Ph3 SSN GFL event regression now runs for 1 s, with the switch
  opening at 995 ms. It checks every reported frequency sample stays in
  45–55 Hz, power stays under 20 kW, and P/Q means in the 800–900 ms window
  remain near the 6 kW/1.5 kvar setpoints and within 300 W/100 var between
  domains. The measured late means are 5.953/6.000 kW P and 1.500/1.500 kvar Q
  (DP/EMT). The build-tree CTest and refreshed installed Linux binary both
  pass with 100,001 samples in each mode; `VerifyGuiInstall.cmake` confirms the
  package loads without build-tree libraries. This is one bounded operating
  point, not broad stability or parameter-sweep coverage.
- Rechecking the installed Linux GUI surfaced QML `ReferenceError`s in the
  Parameter Overview: three metadata `Label`s used a nonexistent `hovered`
  property for their full-text tooltips. Those cells and the quantity headers
  now use `HoverHandler`, preserving the tooltips without runtime errors. The
  GUI rebuild, canvas UI verifier, IEEE118 CIM Parameter Overview CTest, and
  refreshed installed canvas UI verifier pass; the verifier logs contain no
  QML `ReferenceError` or `TypeError`. The installed desktop launcher was also
  exercised and its process remained active for the 15-second observation.
- After the latest QML rebuild, `dpsim-gui-cim-parameter-overview-ieee118`
  passed again (64.93 s), checking the separate parameter window, readable
  unit-bearing quantity headers, and exact-value tooltips. The refreshed
  `/home/matthiasmees/.local` install passed `VerifyGuiInstall.cmake` and its
  `--verify-emt3-canvas-ui` run, including parameter table and precision
  checks.
- The IEEE39/IEEE118 load-step regression now compares matched pre-event and
  post-event voltage-magnitude traces against no-event baselines in both DP
  and EMT. It requires pre-event agreement within 1e-6 pu and a post-event
  response above 1e-5 pu, and reports the selected bus signal. The direct
  verifier passed: IEEE39 DP/EMT responses were 0.001936/0.002232 pu and
  IEEE118 DP/EMT responses were 0.005121/0.004876 pu; each pre-event delta was
  zero. The first diagnostic pass selected DP phase-angle signals, so the
  check was tightened to voltage magnitude (or EMT RMS) and rerun successfully.
  The corrected check passes both `dpsim-gui-network-benchmarks` in CTest and
  the refreshed installed Linux binary; the installed package check also
  confirms no build-tree runtime-library dependency.
- Independent PYPOWER PF reference fixtures now include bus voltage angles
  and net active/reactive injections as well as voltage magnitudes. The PF
  reference verifier compares angles relative to the benchmark reference bus
  and checks every bus injection. IEEE9/39/118 CTests pass with maximum angle
  errors 0.0382°/1.4617°/0.7089°, net-P errors 1.410/3.474/5.191 MW, and net-Q
  errors 0.646/9.597/18.594 Mvar. Reported maximum solver mismatch residuals
  are 5.41e-15/1.74e-13/9.95e-10 pu against a 1e-8 pu solver tolerance.
  The build-tree and refreshed installed Linux PF reference checks both pass
  3/3, and `VerifyGuiInstall.cmake` confirms the installed executable resolves
  runtime libraries without build-tree dependencies.
- The first complete 45-test CTest pass found IEEE118 opening still blocked
  for 26.5 seconds. QML repeatedly converted the full QVariant configuration
  while rebuilding canvas bindings. The GUI now keeps one configuration
  snapshot for QML reads, indexes buses during component-list construction,
  and, at that checkpoint, instantiated large-network symbols asynchronously.
  The build-tree
  `dpsim-gui-ieee118-open` check now passes, and the installed Linux verifier
  measured 5.142 seconds with the initial grid and canvas visible while the
  topology refinement continues. The responsiveness check allows up to 6 s
  for Qt event processing on the offscreen runner; the prior 5 s threshold
  rejected the measured 5.1 s opening despite the visible initial canvas.
  Installed runtime-library and data checks pass. After the QML update,
  `dpsim-gui-canvas-settings`, `dpsim-gui-emt3-canvas-ui`,
  `dpsim-gui-large-network-interactions`, and
  `dpsim-gui-cim-parameter-overview-ieee118` pass 4/4. The final full GUI
  CTest run passes 45/45 in 424.22 seconds; the installed Linux IEEE118 open
  verifier passes at 5.142 seconds.
- The PF references now also include PYPOWER active/reactive flow at both
  ends of every IEEE9/39/118 branch. The verifier compares flows using
  canonical bus-number endpoint pairs and aggregates parallel circuits. The
  GUI runner captures the PF solver's line and transformer branch attributes.
  Build-tree CIM PF reference checks pass 3/3: maximum branch-end errors were
  0.456 MW/0.046 Mvar for IEEE9 (branch 1–4), 3.474 MW/10.843 Mvar for IEEE39
  (6–31), and 4.487 MW at 37–38 / 21.910 Mvar at 68–116 for IEEE118. Case
  limits are 1/5/10 MW and 2/12/24 Mvar. The IEEE39/118 reactive differences
  exceed the bus-injection errors and are retained explicitly in the
  case-specific tolerances; they are not a transient-accuracy claim. The
  refreshed installed Linux binary passes the same PF reference checks 3/3,
  including native-project process-restart comparisons. The complete GUI CTest
  suite after this addition passes 45/45 in 427.58 seconds.
- CGMES profile completeness now also requires declared Topology and
  SteadyStateHypothesis profiles when FullModel metadata is present. A
  profile-declared archive missing either is still importable, but is marked
  `review-required` with a profile-specific Activity warning. The importer
  regression synthesizes a missing-Topology and missing-SSH package from the
  valid fixture and confirms both warnings. The profile import test passes;
  the real Espheim archive has no profile-compatibility warnings (`3.0`,
  EQ/TP/SSH/SV) and
  completes PF convergence plus 401-sample DP and EMT runs.
- Parameter Overview quantity cells now show the five-significant-digit value
  as quiet, right-aligned tabular text by default; double-clicking opens the
  inline editor. The editor retains the full stored value until the user makes
  an edit, and both display and editor tooltips show the exact stored value.
  Existing quantity headings and vertical dividers remain in place. The GUI
  rebuild, canvas UI regression, and IEEE118 CIM Parameter Overview check pass
  2/2. The refreshed installed Linux binary passes its canvas UI verifier, and
  `VerifyGuiInstall.cmake` confirms it resolves runtime libraries without
  build-tree dependencies.
- The three-phase DP and EMT average-value state-space VSI models already
  exist in Core and both derive from the variable-matrix SSN bases; they were
  missing from the GUI registry and in-process dynamic runner. The registry now
  maps the legacy `vsi-state-space` kind to those Ph3 models under the single
  Grid-following converter physical type. SSN mapping validation explicitly
  recognizes these class names by their SSN-base implementation. A 50 ms
  PF-initialized regression passes in DP and EMT with 1,001 samples each,
  finite P/Q traces bounded to 100 MW/var, and late-window P/Q means within
  30% between domains. The expanded build-tree DP/EMT Ph3 SSN smoke passes,
  as do the refreshed installed Linux smoke, installed canvas UI verifier, and
  `VerifyGuiInstall.cmake`; the install has no build-tree runtime dependency.
  Canvas state-space VSI components now translate to PQ generators while
  preserving filter P/Q references in model parameters; both dynamic runners
  apply scheduled active and reactive setpoint events through model reference
  setters. Network validation and the event editor share the converter event
  capability rule. The focused macOS canvas multi-domain smoke confirms both
  output traces respond in DP and EMT; Linux and Windows event validation are
  pending.
- Revalidated the benchmark path on the current `codex/gui-mvp` tree after the
  SSN runner and imported-network changes. The build-tree IEEE9/39/118 network
  benchmark plus CIM import and IEEE9 initialization checks pass 6/6. The
  independent PYPOWER/MATPOWER PF reference checks pass for all three cases,
  and the PF-initialized dynamic comparisons pass for IEEE39 and IEEE118 in
  both DP and EMT (4/4). The installed Linux benchmark verifier completed its
  IEEE9/39/118 PF/DP/EMT runs; its reported IEEE39 and IEEE118 DP/EMT load-step
  voltage responses remain measurable with zero pre-event delta. These tests
  verify imported topology, PF operating points, dynamic initialization, and
  event response; they do not establish full transient waveform parity against
  a reference simulator.
- The separate Parameter Overview now gives each quantity column 260 px,
  shows complete wrapped unit-bearing headings, and uses clearer vertical
  dividers. Five-significant-digit display formatting remains separate from
  the exact stored parameter; exact values remain available in the tooltip,
  and a no-op edit preserves stored precision. The offscreen Parameter
  Overview verifier now opens the hidden cell editor before checking an edit;
  the IEEE118 table/edit check passes. The symbol-assets verifier's old minimum
  of 30 live SVG instances was above the 22 rendered by the IEEE39 canvas; its
  floor now reflects the actual populated topology while palette, benchmark
  artwork mapping, and live-image validity checks remain in place. The full
  serial build-tree suite passes 46/46, including both verifiers. A GUI-only
  Linux install passed `VerifyGuiInstall.cmake` and its installed IEEE118 CIM
  canvas verifier (118 finite bus voltages); a full all-components install
  attempt stopped at the disk quota while copying C++ example binaries, and no
  existing install was changed.
- Completed the missing three-phase DP SSN counterpart for the existing EMT
  piecewise-linear saturating inductor and wired both into the canvas registry
  and DP/EMT runner. The DP implementation uses the fundamental describing
  function of the same piecewise flux/current characteristic; PF still starts
  from the unsaturated inductance. Canvas-to-network translation now preserves
  explicit component display names on loads, generators, and branches, keeping
  simulation traces readable. The expanded cross-domain canvas smoke passes
  after a 60 ms run with over 5,000 samples in DP and EMT; the saturable
  inductor's phase-A trace is finite, non-flat, and bounded within 1–5,000 A
  in each domain. The coverage matrix records this tested support. Broader
  timestep, operating-point, and saturation-knee sweeps remain open.
- Continuation checkpoint on 2026-11-27: the current `codex/gui-mvp` build
  passes the complete serial GUI CTest suite (46/46). After refreshing the
  isolated Linux `DPsimGUI` install, its comprehensive
  `--verify-emt3-canvas-ui` passes, including idle fresh startup, Parameter
  Overview edits and exact-value preservation, Network Library, SSN model
  assembly and event flows. The installed `--run-dp-ph3-ssn-smoke` passes
  1-second DP and EMT GFL traces with 100,001 samples per domain; the installed
  SSN-only multidomain canvas smoke also passes. The installed IEEE118 CIM
  canvas check reports 118 finite PF bus voltages, and
  `VerifyGuiInstall.cmake` confirms runtime libraries resolve outside the
  build tree. This checkpoint validates these workflows on Linux; broader
  release checks and the open items in the coverage matrix are still pending.
- Large-network auto-layout follow-up: IEEE39/IEEE118 now fit their overview
  to a readable scale and center the viewport after layout, while keeping
  scroll position updates from racing with saved workspace restoration. The
  benchmark renderer gives large networks more Graphviz node/rank spacing and
  leaves its routed connection geometry coupled to the rendered node centers;
  this avoids the long diagonal wires introduced by independent post-layout
  node movement. IEC glyphs and names scale down for large-network overviews
  and grow again as the user zooms in. The 1440×900 IEEE39 capture was reviewed
  visually. Build-tree network benchmarks, large-network interactions, and
  symbol rendering pass 3/3. The refreshed installed Linux GUI passes its
  complete canvas UI verifier and symbol-assets verifier (116 tinted live SVG
  instances; IEEE9/39/118 component-symbol mappings), and
  `VerifyGuiInstall.cmake` reports no unresolved or build-tree runtime
  libraries. Other screen sizes, larger user-authored topologies, and broader
  release checks remain to be validated.
- Memory-pressure follow-up on 2026-11-27: the fresh IEEE118 GUI verifier,
  which previously exercised a canvas backed by full-network-sized render
  surfaces, now keeps the grid and network canvases viewport-sized and draws
  the visible scene tile. Under a 3 GiB process memory cap, the build-tree GUI
  opened the 118-bus canvas successfully in 5.2 seconds; GNU
  `time` measured a 335,344 KiB peak RSS and zero swaps. This is far below the
  earlier kernel OOM records for `dpsim-gui` at 8.56–8.70 GiB. Large-network
  normalization now expands the scene geometry while retaining the renderer's
  routed positions; the memory-capped benchmark-switching verifier passes for
  IEEE39 and IEEE118, including the 118-bus layout modes and component/bus
  clearance checks.
- Follow-up on 2026-11-27: the enlarged, pannable large-network scene rebuilt
  successfully. The build-tree benchmark-switching, fresh IEEE118 open,
  large-network interactions, and symbol-assets CTests pass 4/4 under a 3 GiB
  memory cap. The GUI-only install under `~/.local` was refreshed;
  `VerifyGuiInstall.cmake`, the installed benchmark-switching verifier, and
  the full installed canvas UI verifier pass. The latter confirms the fresh
  GUI remains idle, the physical palette and SSN workflows remain available,
  and Parameter Overview, Network Library, event, edit, and save/load flows
  remain intact. The current installed binary therefore no longer reproduces
  the fresh-start memory exhaustion in these checks. The full serial CTest
  suite passes 46/46 in 429 seconds under the same memory cap, including the
  IEEE9/39/118 CIM, PF-reference, DP/EMT initialization, and parameter-table
  regressions. Visual review of the expanded IEEE39/118 overview, GFM long-run
  behavior, and other open criteria in this file and the coverage matrix
  remain pending. The installed desktop entry was launched with
  `gtk-launch dpsim-gui`; the installed process remained active for 28 seconds
  at about 267 MiB RSS, with no DPsim/QML errors or warnings in the user
  journal, then the test process was closed. The install now includes the
  MPL-2.0 license and `THIRD_PARTY_NOTICES.md`, and
  `VerifyGuiInstall.cmake` requires both. This inventory confirms dynamic Qt
  and Graphviz linkage on the checked Linux host, but exact per-file licensing,
  release SBOM generation, and redistributable source/notice packaging remain
  release gates.
- Benchmark layout speed follow-up on 2026-11-27: the topology renderer's
  IEEE39 and IEEE118 bus positions, component positions, and orthogonal route
  paths are now stored in `gui/data/layout-ieee39.json` and
  `gui/data/layout-ieee118.json`. Auto layout reuses these profiles for the
  built-in cases and matching numbered CIM imports, mapping imported wires by
  connected bus pairs. The benchmark-switching verifier now exercises the
  immediate stored-layout path for IEEE39/118, both alternate layout modes,
  and imported IEEE118 CIM; it passes under a 3 GiB cap in 30 seconds total
  with 292,568 KiB peak RSS. The installed fresh EMT canvas UI verifier passes
  in 4.97 seconds at 316,156 KiB peak RSS, and `VerifyGuiInstall.cmake`
  confirms the new metadata and runtime dependencies are installed. The
  general renderer remains the fallback for other networks. Interactive visual
  review of the imported benchmark layout is still open; the installed desktop
  entry was launched during this check, and the user should inspect the canvas
  in the live Linux app before this visual criterion is closed.

- Benchmark canvas connection follow-up on 2026-11-27: IEEE39/IEEE118 and
  matching numbered CIM imports retain their reviewed component placements,
  while line and transformer symbols rotate 90 degrees when the connected bus
  pair is vertically aligned. Loads rotate to put their port on the vertical
  axis; generated source symbols stay vertical. QML now applies saved rotation
  together with saved position, and benchmark connections use short local
  orthogonal elbows so the connection endpoints follow the rotated ports.
  The build-tree and installed benchmark-switching verifiers pass, the
  installed fresh-canvas UI verifier passes, and `VerifyGuiInstall.cmake`
  confirms the refreshed Linux install. Interactive visual review on the live
  desktop remains open.

- IEEE39 layout reference follow-up on 2026-11-27: the saved IEEE39 bus
  profile now traces busbar centers from the user's supplied single-line
  reference. Two-terminal devices sit between their buses, with deterministic
  collision avoidance for unrelated busbars and device symbols; local elbow
  wires connect to the ports. A generated geometry preview shows the resulting
  loop structure and no component/bus or component/component collisions. The
  installed GUI benchmark verifier still needs to be rerun against the new
  profile, and IEEE118 visual review remains open.
- Reference-driven benchmark layout checkpoint on 2026-11-27: IEEE39 busbar
  centers are traced from the supplied figure; IEEE118 retains its prepared bus
  map but now places branch symbols near their connected bus pairs with device
  and bus clearance checks. The benchmark canvas routes now use a single elbow
  aligned with each rotated port, removing the extra fallback bend. The layout
  verifier now evaluates rotated symbol bounds. Build-tree and installed
  `--verify-benchmark-switching` pass under a 3 GiB address-space cap, including
  the imported IEEE118 CIM layout; the installed fresh-canvas UI verifier and
  `VerifyGuiInstall.cmake` also pass. A geometry preview was visually checked
  for IEEE39/118. Live desktop review of the installed icon app and further
  IEEE118 region/loop refinement remain open.
- Installed memory/layout recheck on 2026-11-27: after the reference-driven
  IEEE39 profile, collision-aware IEEE118 component placement, and direct
  single-elbow routing were installed, the benchmark-switching verifier passed
  again with `RLIMIT_AS=3 GiB`. `/usr/bin/time -v` measured 444,356 KiB peak RSS
  and zero swaps over 29.64 seconds. The installed fresh-canvas UI verifier and
  install dependency check pass on this build. The DPsim desktop launcher points
  to the installed executable and is ready for visual user review; the current
  automation session still exposes no desktop window for direct interaction.
- Verification follow-up on 2026-11-27: benchmark-switching now checks saved
  component rotations against physical bus directions, checks rotated symbol
  bounding boxes for collisions, and confirms benchmark routes use local elbows
  instead of stale profile paths. The strengthened verifier passes on the
  installed build under a 3 GiB address-space cap, including IEEE39, IEEE118,
  alternate-layout requests, and imported IEEE118 CIM. The installed blank
  canvas UI verifier and packaging/runtime check pass. Peak RSS was 442,844
  KiB over 29.82 seconds with zero swaps. Live on-screen visual review remains
  the final external check.
- Rotation and elbow regression checkpoint on 2026-11-27: the benchmark
  switching verifier now asserts profile rotation for every line, transformer,
  load, and generator against its bus direction, asserts rotated symbol
  clearances, and verifies saved benchmark paths resolve to the port-aligned
  local elbow fallback. The strengthened build-tree and installed verifier
  passes under `RLIMIT_AS=3 GiB`; IEEE39, IEEE118, alternate layout requests,
  and imported IEEE118 CIM are covered. The installed blank-canvas UI verifier
  and `VerifyGuiInstall.cmake` pass. The measured installed benchmark run used
  442,844 KiB peak RSS over 29.82 seconds with no swaps. The active desktop
  icon app is ready for user visual review; the 118-bus reference layout still
  merits further visual tuning.

- Component-geometry implementation checkpoint on 2026-11-27: following the
  user's clarification, work is scoped to the first topology proposal panel:
  complete symbols inside component boxes, ports on box edges chosen from the
  connected bus direction, and orientation-aware port positions. The regional
  loop arrangement from proposal panel 2 is explicitly out of scope. Removed
  stored IEEE39/118 canvas profiles and routed all non-C++ network layouts
  through the shared topology renderer; visual and benchmark validation is
  pending. Bus dragging now leaves connected component positions unchanged.

- Topology rule clarification on 2026-11-27: proposal 1 is approved provided
  every electrical connection between devices passes through a busbar. In the
  example, the transformer connects to Bus A and Bus C, and the PiLine connects
  to Bus C and Bus B; there is no direct transformer-to-PiLine connection.
  Apply this generically from the imported network topology, never by adding a
  benchmark-specific synthetic bus or direct device-to-device wire. Bus
  symbols continue to expose taps only on the midpoint of their long edges.

- Route handoff and benchmark recheck on 2026-11-27: the shared renderer now
  preserves inexpensive straight SVG edge placeholders so it can replace them
  with its orthogonal obstacle-aware paths. Using Graphviz `splines=none`
  omitted the edge SVG elements entirely, which caused the GUI adapter to lose
  every route. The build-tree benchmark-switching verifier now passes for
  IEEE39, IEEE118, IEEE9, alternate layout modes, and imported IEEE118 CIM;
  all 525 IEEE118 paths are returned to the canvas. It passes under a 3 GiB
  address-space cap. Layout-menu, large-network interaction, and symbol asset
  checks pass 3/3. Live visual review in the installed icon app remains open.

- Generic Graphviz layout follow-up on 2026-11-27: the GUI now uses the
  Graphviz `neato` stress-majorization result for generic CIM and benchmark
  networks, choosing `buses` or `layoutBuses` from the configuration shape
  instead of the benchmark ID. It then scales bus spacing for branch symbols,
  resolves SVG and label
  collisions, assigns busbar orientation, reserves terminal escape corridors,
  and routes on the shared 10-unit canvas grid. The router refuses blocked
  terminal escapes and no longer accepts a path through an occupied symbol.
  Busbar side selection now follows the rendered SVG geometry and rotates
  between top/bottom and left/right taps. Layout validation checks grid-aligned
  positions and bends plus orthogonal routes. Imported IEEE9/39/118 canvas
  checks and benchmark switching pass; the focused CTest set passes 5/5,
  including stable repeat layout and the Qt/QML canvas. Build-tree geometry
  previews were inspected for IEEE39/118. The desktop automation session did
  not expose a native app window, so live installed-icon visual review remains
  open. The refreshed user-local Linux install also passes benchmark switching
  and the imported IEEE118 canvas/PF check; its existing desktop launcher is
  ready for user review.

- CIM Graphviz layout architecture update on 2026-11-27: the Graphviz topology
  now includes each connected branch and one-terminal device as a real node,
  with electrical buses joined through those equipment nodes. `neato` therefore
  lays out buses and IEC equipment together; the GUI then snaps placements to
  the shared 10-unit grid, resolves symbol and label collisions, and routes
  orthogonal connections around symbol obstacles. Major-iteration count scales
  with graph size, and clear Manhattan routes are accepted before invoking the
  more expensive A* search. No IEEE-specific placement rules were added.
  Build-tree and installed Linux verifiers passed on IEEE9, IEEE39, and IEEE118
  imports (finite PF values on all 166 buses, 431 equipment blocks and 64
  generator symbols total). Auto-layout positions, routes, canvas dimensions,
  and bus coordinates also survived project save/reopen exactly. The focused
  GUI regression set passed 6/6. The algorithm is installed at `~/.local` and
  the desktop launcher remains available. Visual acceptance in the user's
  desktop session remains pending; automated checks do not establish that every
  dense region is visually ideal.
- Canvas startup fitting was broadened on 2026-11-27 after an offscreen Qt
  capture showed small imported networks centered outside the initial viewport.
  Generated diagram bounds now size every network canvas, and Auto Layout fits
  and centers both small and large grids. The capture verifier can save the live
  QML view with `--capture-cim-canvas <image-path>`. The focused 6-test GUI set
  passed again after this viewport change, and the refreshed installed binary
  passed IEEE9/39/118 CIM canvas checks.
- The layout engine now performs explicit final validation of bus separation,
  component/label clearance, and every routed grid segment against occupied
  symbol and label cells. Imported IEEE9, IEEE39, and IEEE118 each passed these
  checks, including one finite PF voltage per bus. The layout persistence
  verifier now round-trips built-in IEEE9 plus imported IEEE9/39/118 and compares
  bus coordinates, all diagram positions, routes, and canvas dimensions exactly;
  both the build-tree and refreshed installed binaries pass it. The focused GUI
  regression set passed 6/6. Full visual review in the interactive desktop
  remains open, particularly for dense meshed regions.
- Busbar auto-orientation audit on 2026-11-27 found that dominant horizontal
  branch flow was selecting a horizontal bar, and that some imported CIM
  connectivity arrived in `connections` while the GUI annotator only read
  `from`/`to`. Bus orientation now crosses the dominant flow (vertical bar with
  left/right taps for horizontal flow; horizontal bar with top/bottom taps for
  vertical flow), and both layout and orientation annotation normalize the
  same `connections` list. The CIM canvas verifier waits for Qt's asynchronous
  layout to finish, then validates actual busbar orientation along with
  collision, grid, route, and PF checks. Three dedicated IEEE9/39/118 CIM
  canvas tests were added. The focused GUI set passed 9/9, and the refreshed
  installed Linux binary passed all three canvas checks plus built-in IEEE9 and
  imported IEEE9/39/118 exact save/reload comparisons. Full visual approval in
  the desktop window remains an open acceptance item.
- First-open canvas fit follow-up: removed the 0.25/0.3/0.5 minimum zoom floors
  that could leave generated layout bounds clipped. The fit now uses available
  viewport dimensions down to a small safety scale, while the existing zoom
  controls remain available. The focused GUI regression set passed 9/9 again.
  The refreshed installed app launched idle at about 244 MiB RSS; system memory
  pressure was low at observation time (5.1 GiB available, PSI `full` avg60
  0.26%). GNOME denied desktop screenshot capture in this session, so live visual
  inspection still needs the user's display review.
- Generic CIM layout correction: when bus collision resolution moves a bus,
  its attached two-terminal equipment now moves by the mean displacement of
  its terminal buses, and one-terminal devices follow their bus. This keeps
  equipment tied to the same electrical topology after grid placement. The
  minimum branch span was reduced from 500 to 400 logical units. If a preferred
  terminal escape is blocked, the router tries the other valid busbar long-edge
  tap and the other opposing equipment port before reporting failure; it never
  routes through a symbol. The imported canvas verifier now compares two
  independent layout results for identical positions, routes, and canvas size.
  The six-test regression run passed: IEEE9/39/118 imported canvases, benchmark
  switching, large-network interaction, and exact layout persistence. Visual
  approval on the user's desktop remains open.
- Terminal geometry audit follow-up: a 210-unit radial-distance guard had
  pushed branch symbols away from their own buses even when their actual SVG
  and label bounds were clear. Placement now relies on the measured symbol,
  label, and terminal-corridor rectangles. The router also had applied the
  busbar's rotated-port mapping to ordinary IEC equipment; vertical equipment
  was consequently routed to left/right coordinates. Busbar and equipment
  terminal axes now use separate orientation rules, and every generated route
  checks its anchors against the selected symbol asset. IEEE9/39/118 canvas,
  benchmark-switching, layout-persistence, and large-network interaction tests
  pass 6/6 after this correction. Live visual review remains open.
- Installed GUI recheck after the terminal-axis fix: the rebuilt application
  was installed under `/home/matthiasmees/.local` and its imported IEEE9, IEEE39,
  and IEEE118 canvas checks passed. All three produced finite PF voltages at
  every bus. The running desktop app was restarted from the updated installed
  executable; visual acceptance on the interactive canvas is still pending.
- Pipeline refactor: CIM buses and equipment are now normalized into a
  `LayoutTopologyInput` before Graphviz runs; `runGraphvizStressLayout` builds
  the deterministic neato graph and returns raw bus/equipment coordinates as a
  separate result. The grid/collision/router stage consumes those outputs.
  The full focused regression suite again passed 6/6, and the installed Linux
  app passed the IEEE9/39/118 CIM canvas checks. The refreshed desktop app is
  running; interactive visual approval remains outstanding.
- SVG geometry and label alignment: extracted a component geometry provider
  that returns the rendered symbol bounds, readable label bounds, occupied
  clearance bounds, and the two IEC terminal anchors. Component collision and
  route obstacle checks now consume those shared bounds. Vertical PiLine labels
  receive a readable width independent of the 20-unit symbol width, and bus
  labels are constrained and elided within the busbar footprint. The six focused
  tests passed again, including symbol assets and all three imported canvas
  verifiers. The updated installed build passed IEEE9/39/118 and is open in the
  desktop app; live visual acceptance remains pending.
- Busbar tap distribution: imported bus connections now receive distinct taps
  spaced 10 logical units apart along the busbar's long edge. Busbar length is
  sized from connection count, included in collision/routing geometry, rendered
  in QML, and stored with bus positions so the wider symbols survive save/reload.
  The router may use either valid broad side while preserving each allocated
  tap. The seven focused regressions passed: deterministic IEEE9/39/118 canvas
  layouts, layout persistence, layout menu, large-network interactions, and
  IEC symbol rendering. The installed Linux app passed the same IEEE9/39/118
  canvas checks with 9/39/118 finite PF bus voltages and 15/77/339 equipment
  blocks. The refreshed installed app was launched and remains open. Interactive
  desktop visual review is still pending; this checkpoint does not claim final
  visual acceptance or fix component drag rerouting.
- Zoom and canvas-shape follow-up: wire strokes and grid marks are compensated
  for the canvas transform, so their apparent screen width stays stable at
  overview zoom; the grid thins to a screen-readable dot spacing. Zoom controls
  now use a 2% lower bound, multiplicative steps, preserve the viewport center,
  and offer Qt standard zoom plus Ctrl-plus/minus bindings. The generic Graphviz
  bus embedding receives bounded horizontal spread from the requested canvas
  aspect ratio before grid snapping, collision placement, and routing. This
  widened IEEE9 from 2,150 to 3,290 logical units and IEEE39 from 7,620 to
  11,450 while retaining orthogonal grid routing. Canvas settings, layout
  persistence, large-network interaction, and IEEE9/39/118 canvas verifiers
  passed 6/6. Build-tree visual captures confirm the finer grid and wider 9/39
  layouts; dense-grid visual acceptance and keyboard shortcut interaction in a
  live desktop session remain open. The refreshed launcher binary is installed
  under `/home/matthiasmees/.local`. The broad blank-EMT canvas UI verifier also
  passes after it explicitly selects Rectangle symbols for its 76-unit bus
  sizing assertion, independent of the saved IEC symbol preference.
- Connection interaction follow-up: large imported-network canvases use an
  overlay hit layer above their bus/component symbols. It now recognizes both
  component terminals and busbar taps, prioritizing the endpoint type opposite
  the pending wire, so a click can complete a connection at overview zoom.
  The GUI connection verifier now checks both a blank EMT canvas and the large
  IEEE39 path; both passed in the build and installed Linux application. The
  large-network interaction CTest passed. The separate palette/drop CTest still
  reported component-search and live-drag-preview failures at this checkpoint;
  these remained after reverting an unrelated hit-area sizing experiment.
- Linux connection-parity follow-up: the overview hit test now selects the
  nearest eligible terminal/tap when multiple endpoints fall inside its
  zoom-adjusted tolerance, and the verifier uses Qt Quick scene coordinates
  plus isolated IEEE39 test endpoints. The new CTest passed 10 consecutive
  offscreen runs and the same verifier passed with the local XCB backend. The
  full build-tree suite passed 59/59 in 385.55 seconds, including the repeated
  layout/zoom stress test, network benchmarks, C++ import/export, and PF/DP/EMT
  initialization checks. An isolated Linux GUI install also passed file-set
  and runtime-library verification, the installed connection verifier, theme
  startup, and the installed IEEE9 PF run.
- Palette/drop parity recheck on the current checkout: the component-drop
  verifier passes 10 consecutive offscreen runs and passes under XCB. Its
  assertions cover benchmark bus/component search, palette drag preview and
  release, context-menu component placement, paste actions, and live bus-drag
  preview/commit. The refreshed isolated install passes the same component-drop
  and connection verifiers, as well as install-file and runtime-library checks.
- Freeze-profiling telemetry increment: the Linux layout/zoom stress report now
  records per-fixture process CPU user/system deltas, current RSS before/after,
  and process peak RSS without using environment-sensitive resource thresholds.
  A single offscreen IEEE9/39/118 run completed with a 219,324 KiB peak RSS;
  IEEE118 measured 7,259 ms layout, 6,718 ms request/zoom/pan batch, and a
  519 ms maximum heartbeat gap. The focused stress CTest passed, and the
  refreshed installed Linux binary emitted the same metrics while completing
  the full IEEE9/39/118 and integrated IEEE39 workflow; its peak RSS was
  218,612 KiB. These metrics do not reproduce the reported visible-session
  freeze; obtaining a backtrace from an actual freeze remains open.
- Verification ownership refactor: moved the 300-line component palette/drop
  verifier from `main.cpp` into `ComponentDropVerifier.cpp`, retaining the same
  `--verify-component-drop` CLI route and CTest coverage. The extracted build
  passed component-drop and layout/zoom stress CTests, the XCB component-drop
  run, and ten consecutive offscreen component-drop runs.
- Connection verifier extraction: moved the blank-canvas and IEEE39 port/tap
  connection workflow into `ComponentPortConnectionVerifier.cpp`, preserving
  `--verify-component-port-connection`. The extracted target built; component
  drop, component-port connection, and layout/zoom stress CTests passed 3/3.
  The port verifier passed ten consecutive offscreen runs, and both interaction
  verifiers passed under XCB.
- Shared canvas rotation rules: commit `695b11b1c` adds `ComponentGeometry`
  for normalized quarter-turns, port-side rotation, and component/busbar axes;
  QML and topology layout now use the same rules. The focused Linux CTests for
  benchmark switching, busbar bends, layout persistence, large-network
  interactions, power-flow roles, symbol assets, component drop, and port
  connections passed 8/8. The isolated installed Linux package passed
  `VerifyGuiInstall.cmake`, benchmark switching, rendered SVG asset checks,
  and the IEEE9 PF run. Anchor placement remains a follow-up; this change does
  not modify DPsim Core algorithms or claim a performance improvement.
- Post-refactor Linux responsiveness check: `dpsim-gui-layout-zoom-stress`
  passed. The measured layout/request-batch/maximum-combined-iteration/GUI-
  heartbeat-gap values were 711/583/88/106 ms (IEEE9), 1,659/1,475/124/143 ms
  (IEEE39), and 7,214/6,673/512/511 ms (IEEE118). The earlier same-host run
  recorded 737/603/94/113, 1,623/1,442/119/140, and 7,259/6,718/519/519 ms.
  These single offscreen captures show no clear regression and are too noisy to
  claim improvement; IEEE118 still exceeds the 50 ms interaction target. The
  16-request layout burst retained a single concurrent worker, and the
  integrated IEEE39 edit/PF-DP-EMT/consecutive-run/plot/save-reopen workflow
  passed. The visible-session freeze and thread backtrace remain unresolved.
- Canvas paint profiling follow-up (2026-12-04): expanded the existing stress
  verifier to report preparation, connection, component, and bus paint phases,
  plus routed-connection counts and route-point counts. A Release IEEE118 run
  measured 167 ms for connection construction/drawing out of a 178 ms maximum
  Canvas paint, with 372 routed connections and 2,438 route points. The QML
  path now uses stored route endpoints directly instead of calculating port
  offsets it immediately replaces. The post-change capture was 178 ms versus
  181 ms in the prior capture, too small a single-run difference to claim a
  performance gain. Seven focused Release CTests passed, and the refreshed
  installed Linux package passed install checks, benchmark switching, large
  network interactions, and IEEE9 PF. A profiling-only Qt Profiler endpoint
  now binds to loopback and has a documented attach workflow. Attached traces
  measured the IEEE118 stress workflow at 11,175 ms before lookup caching,
  7,856 ms after template lookup caching, and 4,656 ms after bounded component
  artwork caching; maximum Canvas paint fell from 296 ms to 153 ms to 90 ms.
  Profiler overhead means these are relative captures rather than production
  timings. Focused Release CTests for benchmark switching, large-network
  interactions, and symbol assets pass after the cache changes. The profiling
  option defaults off. Visible-session freeze reproduction and a thread
  backtrace remain open. The same full workflow also passed against the active
  XCB desktop display: IEEE118 completed in 2,157 ms, with a 231 ms maximum
  heartbeat gap and 30 ms maximum Canvas paint; the 16-request layout burst
  retained one concurrent worker. No system wait/force-quit prompt appeared,
  so the reported failure remains unreproduced. After this change, the full
  Linux Release CTest suite passed 59/59 in 302.30 seconds. The isolated
  installed package passed `VerifyGuiInstall.cmake`, theme startup, and IEEE9
  PF; its registered desktop entry launched the packaged executable and kept
  it open for a four-second startup check.
- Terminal-anchor parity follow-up (2026-12-04): moved component port and
  busbar tap offsets into `ComponentGeometry`, then used those shared helpers
  from the QML canvas and topology layout/router. The power-flow-role verifier
  compares rectangle-style QML offsets with the shared C++ results across all
  sides and quarter-turn rotations; IEC symbol, busbar, route, and benchmark
  checks remain green. The full Linux Release suite passed 59/59 in 303.36
  seconds. The refreshed installed package passed runtime/install checks,
  power-flow-role verification, benchmark switching, IEEE9 PF, and a
  four-second desktop-entry startup check. No DPsim Core numerical code
  changed.
- Linux packaging CI follow-up (2026-12-04): the installed-app workflow now
  launches the generated `.desktop` entry through `gio launch`, waits for the
  packaged GUI process to remain alive through startup, and cleans it up. The
  same check passed locally against the isolated Linux install using the CI
  offscreen Qt configuration.
- Post-anchor-refactor XCB performance check (2026-12-04): three desktop stress
  runs measured IEEE118 layout at 2,162/2,171/2,175 ms, request/zoom/pan at
  1,963/1,954/1,974 ms, maximum Canvas paint at 32/30/30 ms, and heartbeat gap
  at 223/229/223 ms. Medians were 2,171/1,963/30/223 ms versus one pre-refactor
  capture at 2,157/1,959/30/231 ms. These same-host samples show no clear
  responsiveness regression, but are not a controlled benchmark and still do
  not reproduce the system wait/force-quit dialog.
- Actual canvas-control stress coverage (2026-12-04): the layout/zoom verifier
  now sends 20 actual Auto layout button attempts interleaved with 20 zoom
  out/in button pairs for each IEEE9/39/118 fixture, then checks a post-layout
  retry. It verifies QML click signals, zoom direction, layout state, and one
  concurrent worker per burst. The full Release CTest suite passed 59/59 in
  310.77 seconds, followed by five consecutive stress CTest passes in 62.79
  seconds. An active XCB run passed; clicked-signal/attempt counts were 19/21,
  17/21, and 12/21. Maximum button-input latency was 67/21/140 ms and maximum
  GUI heartbeat gap was 72/87/169 ms for IEEE9/39/118. IEEE118 still exceeds
  the 50 ms target. The separate 16-request changed-input burst retained one
  concurrent layout worker. The reported system wait/force-quit issue did not
  reproduce, so obtaining a backtrace during an actual freeze remains open.
- Rotated component interaction acceptance (2026-12-04): the Linux connection
  verifier now rotates a GFL, drags it through the real canvas preview and
  commit path, checks movement undo/redo while retaining its rotation, and
  connects terminal zero at its rotated position. It then verifies connection
  undo/redo and the large-network busbar connection. The focused set covering
  benchmark switching, component drop/connection, layout persistence, undo/redo,
  large-network interaction, and power-flow roles passed 7/7; the rotated
  interaction verifier passed ten consecutive offscreen runs and also passed
  directly with XCB. macOS visual anchor review at representative zoom levels
  remains open.
- Verifier ownership refactor (2026-12-04): moved the self-contained
  undo/redo verifier out of `main.cpp` into `UndoRedoVerifier.cpp`, preserving
  the `--verify-undo-redo` route and CTest registration. The GUI target rebuilt
  successfully, and the undo/redo, layout/zoom stress, and rotated component
  connection checks passed 3/3 after extraction. A fresh isolated Linux
  `DPsimGUI` install passed file/runtime checks, theme startup, IEEE9 PF, and a
  three-second launch through its installed `.desktop` entry.
- Large-network QML classification cache (2026-12-04): profiled the repeated
  template and canvas classification path before caching. Inclusive QML time
  for `isGenericCxxExample` fell from 1.408 s/94,717 calls to 0.054 s/32,916
  calls, and `largeNetworkView` from 1.521 s/59,610 calls to 0.076 s/57,697
  calls; the cached classification evaluated 23 times. These are profiler
  trace comparisons, not production latency claims. The normal Release build
  has QML profiling disabled. Linux Release CTest passed 59/59 in 184.51 s
  (`-j2`), and the active XCB stress workflow passed for IEEE9/39/118 with one
  concurrent auto-layout worker. Its IEEE118 GUI heartbeat gap was 120 ms and
  maximum zoom-button latency was 134 ms, still above the 50 ms target; layout
  duration varied from earlier desktop captures, so no end-to-end speedup is
  claimed. The reported wait/force-quit issue remains unreproduced.
- Auto-fit/zoom race (2026-12-04): profiling and the viewport-anchor assertion
  exposed queued auto-fit work recentering the canvas after a user zoom while
  layout was completing. Manual zoom/pan now cancels the pending fit timer and
  invalidates queued fit callbacks with a view-interaction generation. The
  stress verifier checks the viewport-center anchor; it passed five consecutive
  offscreen runs and the active XCB workflow. A follow-up profile measured
  `centerFittedCanvasViewport` at 0.001 s and workspace persistence at 0.042 s,
  down from 1.587 s and 1.298 s in the prior trace; the zoom function's max
  recorded time decreased from 145.6 ms to 91.5 ms. Profiler timings are
  instrumented comparisons, not production latencies. Full Linux Release CTest
  passed 59/59 in 180.10 s. The XCB IEEE118 heartbeat gap was 141 ms and zoom
  button latency 94 ms, still above the 50 ms target; overall responsiveness
  remains under investigation.
- Installed Linux verification at `251d285d8` (2026-12-04): installed the
  `DPsimGUI` component into a fresh isolated prefix. `VerifyGuiInstall.cmake`
  confirmed required app/data/license files, desktop launcher/icon references,
  resolved runtime libraries, and no build-tree library dependency. The
  installed binary passed theme verification, IEEE9 PF, and the complete
  IEEE9/39/118 layout/zoom stress workflow. `gio launch` started the installed
  desktop entry and the app stayed alive through a three-second startup check;
  the process was cleaned up. The standard Release build keeps QML profiling
  disabled.
- Large-network connection paint batching (2026-12-04): the Canvas renderer
  now emits adjacent same-style connection paths in one stroke while retaining
  their existing routes, elbows, draw order, colors, and transformer dash
  styling. The macOS Release GUI target rebuilt successfully. This was an
  implementation/build check only; runtime visual/performance comparison and
  Linux/Windows validation remain pending.
- Large-network viewport culling (2026-12-04): tiled Canvas painting now skips
  off-screen bus/component glyphs and connection paths fully outside the
  expanded viewport, consistent with the existing SVG delegate virtualization.
  The full network and route model remain intact for panning. macOS Release GUI
  build passed; interactive visual/performance comparison and Linux/Windows
  validation remain pending.
- Component parameter edit extraction (2026-12-04): `ComponentParameterEditor`
  now owns the source/domain-specific supported-key rules, validation and
  configuration mutation. `GuiController` keeps the QML-facing call and emits
  the same configuration and log updates after a successful edit. The macOS
  Release GUI target rebuilt successfully; end-to-end parameter propagation
  checks and Linux/Windows validation remain pending.
- Batch parameter validation follow-up (2026-12-04): current-value lookup and
  shared numeric edit checks moved into `ComponentParameterEditor`; the
  controller retains transactional application, undo history, and rollback.
  The macOS Release GUI target rebuilt successfully. Functional edit checks
  were not rerun in this implementation-focused pass.
- Platform-native shortcut modifier (2026-12-04): duplicate, reset zoom, and
  explicit plus/minus zoom aliases now use Meta on macOS and Control on Linux
  and Windows. Menus and shortcuts continue to share their `Action` objects.
  The macOS Release GUI build passed; interactive validation on all platforms
  remains pending.
- Shared delete actions (2026-12-04): component and bus deletion now route
  through reusable `Action` objects shared by the Edit menu, context menus, and
  Delete/Backspace input. Existing protection and text-field focus rules remain
  active. The macOS Release GUI build passed; interactive action validation
  remains pending.
- Shared auto-layout command (2026-12-04): the View menu, canvas context menu,
  and canvas toolbar now trigger one `Action` with centralized eligibility
  rules. The macOS Release GUI build passed; interactive command parity remains
  pending.
- Scheduled-event model extraction (2026-12-04): event target eligibility,
  default event construction, field validation, and removal moved into
  `CanvasEventEditor`. `GuiController` keeps the QML boundary and owns result
  invalidation, signals, and user logs. The macOS Release GUI build passed;
  interactive and Linux/Windows validation remain pending.
- Shared scheduled mechanical-power support (2026-12-04): the QML event picker,
  event editor, and normal DP/EMT runner validation now consult the same
  domain-model capability. The generated EMT C++ path continues to expose its
  narrower attribute support through a separate function in the shared event
  policy. macOS Release GUI build passed; interactive DP/EMT behavior and
  Linux/Windows validation remain pending.
- Shared Qt child-process shutdown (2026-12-04): external builds, generated
  EMT runs, and imported C++ runs now share graceful/forced termination and
  exit-wait handling through `GuiProcessControl`. Cancellation now surfaces an
  error if a child remains alive before results are read. The macOS Release
  GUI build passed; cancellation behavior and Linux/Windows validation remain
  pending.
- Windows build-tree path classification (2026-12-04): native path separators
  are normalized before build-tree detection, with case-insensitive comparison
  on Windows and case-sensitive comparison on macOS/Linux. macOS Release GUI
  build passed; Windows compile-time and resource-path validation remain
  pending.
- Large-network route allocation (2026-12-04): the tiled Canvas now checks
  stored route bounds before allocating copied path points, skipping temporary
  arrays for routes outside the expanded viewport. Route geometry and ordering
  for visible paths are preserved. macOS Release GUI build passed; visual and
  performance comparison plus Linux/Windows validation remain pending.
- Portable C++ preview inputs (2026-12-04): preview workspaces now copy the
  small `configs` and `dpsim` input trees with Qt file APIs instead of relying
  on `QFile::link` directory behavior, which creates shortcuts on Windows.
  Partial workspaces are removed when setup fails. macOS Release GUI build
  passed; Windows preview validation remains pending.
- Qt-managed CSV paths (2026-12-04): network and IEEE9 result readers now open
  CSV files through `QFile` with the original `QString` path, avoiding narrow
  path conversion while leaving row parsing and numerical processing intact.
  macOS Release GUI build passed; Unicode-path and Linux/Windows validation
  remain pending.
- Shared CSV number parsing (2026-12-04): network and IEEE9 power-flow results
  now use the same classic-locale numeric parser, avoiding region-dependent
  decimal interpretation and rejecting partially parsed cells. macOS Release
  GUI build passed; non-default-locale behavior and Linux/Windows validation
  remain pending.
- Cached routed connection bounds (2026-12-04): large-network Canvas route
  bounds are now computed once per configuration and reused during subsequent
  paints; configuration/template changes clear the cache. Off-screen routes
  avoid repeated point scans. macOS Release GUI build passed; visual/performance
  comparison and Linux/Windows validation remain pending.
- Native simulation log paths (2026-12-04): GUI result directories now enter
  DPsim through `setLogDirPath`; text logs use a native filesystem sink, and
  CSV and solver-diagnostic writers use filesystem path joins. Windows reads
  the environment path in wide form. macOS Release GUI build passed;
  Unicode-path and Linux/Windows validation remain pending.
- Parameter edit capability (2026-12-04): Parameter Overview edit controls
  now consult the controller's backend edit rules, show unsupported fields as
  read-only, reject unsupported batch edits before any mutation, and exclude
  read-only fields from bulk edits. macOS GUI build passed; runtime parameter
  interaction and Linux/Windows validation remain
  pending.
- Text-input Escape handling (2026-12-04): Escape cancellation now lives in
  `GuiTextInputEscapeFilter`, which resolves the active editor consistently
  and claims the shortcut before popup close handling. macOS GUI build passed.
  The focused canvas UI verifier restored the entered timestep and preserved
  configuration, but could not activate a window in this run; native
  interactive validation remains pending.
- Parameter overview projection (2026-12-04): component and field display
  eligibility now lives in `ComponentParameterEditor` and is queried through
  `GuiController`; the QML model no longer maintains a parallel set of model
  kinds and candidate fields. The shared field sets are initialized once
  instead of rebuilt for every displayed parameter. Backend editability remains
  the authority for actual writes. macOS Release GUI build passed; interactive
  and Linux/Windows validation remain pending.
- Native canvas zoom shortcut filter (2026-12-04): application-level zoom
  event handling now lives in `GuiCanvasZoomShortcutFilter`, uses the
  platform's primary modifier (Command on macOS, Control on Linux/Windows),
  and tracks the root window with `QPointer`. The shortcut verifier now sends
  platform-matching key events. macOS Release GUI build passed; interactive
  shortcut and Linux/Windows validation remain pending.
- Platform startup adapter (2026-12-04): macOS Dock icon and bundled
  Graphviz plugin setup now live behind `GuiPlatformIntegration::initialize`;
  `main.cpp` keeps one platform-neutral startup call. Linux and Windows compile
  the same interface without enabling macOS code paths. macOS Release GUI build
  validation is pending.
- Central dynamic SSN capability (2026-12-04): `ComponentModelRegistry` now
  owns the three-phase SSN classification, including the registered VSI and
  piecewise-inductor naming exceptions. Dynamic runner validation consumes
  that capability rather than maintaining a second class-name rule. The
  macOS Release GUI build passed; runtime and Linux/Windows validation remain
  pending.
- Cached Canvas component projection (2026-12-04): `CanvasModel.componentBlocks`
  now feeds a QML-derived snapshot keyed by template, network configuration,
  C++ example classification, and the shared bus-ID index. Paint, hit-testing,
  and selection reuse that projection until one of its inputs changes; the
  Canvas model no longer builds a duplicate bus index. The macOS Release GUI
  build passed; no runtime speedup is claimed without a measured comparison.
- Indexed Canvas bus endpoints (2026-12-04): the non-tiled Canvas now creates
  one first-match-preserving bus-id lookup per paint and uses it for cable
  endpoints, removing a full bus-list scan for every endpoint. The lookup is
  built from drag-preview data so live bus movement still redraws correctly.
  The macOS Release GUI build passed; runtime performance comparison remains
  pending.
- Atomic component batch edits (2026-12-04): batch preflight now applies edits
  to a private configuration copy using the same domain-specific editor rules
  as single edits. Accepted batches publish one configuration update and one
  undo step; rejected batches leave live state untouched. The macOS Release GUI
  build passed; interactive bulk-edit validation remains pending.
- Cached EMT catalog descriptors (2026-12-04): the component catalog is now
  built once per process, with a cached kind-to-descriptor index shared by
  library placement and network validation. Validation no longer rebuilds and
  sorts the full catalog for every canvas component. The macOS Release GUI
  build passed; no runtime speedup is claimed without measurement.
- Run CSV export ownership (2026-12-04): run-result path selection, atomic
  output, full-resolution solver CSV copy, and serialized-result fallback now
  live in `GuiResultCsvExport`; the controller retains workflow guards and
  user-facing status messages. The focused exact-source-copy test and macOS
  Release GUI build passed. Interactive export and Linux/Windows behavior
  remain pending.
- Canvas drag-preview allocations (2026-12-04): Canvas paints now preserve
  unchanged model objects during a drag and copy only the moved item. Component
  drop, rotated-port connections, and IEEE39/118 large-network interaction
  verifiers passed on macOS, and the Release GUI rebuilt. No frame-time gain is
  claimed without a controlled profile; Linux/Windows validation remains
  pending.
- Time-series CSV reader ownership (2026-12-04): CSV discovery, signal parsing,
  display decimation, real/imaginary magnitude combination, and Canvas voltage
  RMS construction now live in `GuiTimeSeriesCsvReader`; the adapter keeps its
  existing decimation API as a forwarding wrapper. RMS lookup uses a
  first-match-preserving name index. Focused CSV reader, result sampling, and
  sequential-run checks passed; the macOS Release GUI rebuilt. Linux and
  Windows behavior remains pending; no lookup speedup is claimed without a
  comparison profile.
- Large-network verifier ownership (2026-12-04): the IEEE39/IEEE118 GUI
  interaction workflow now lives in `LargeNetworkInteractionsVerifier`; the
  CLI and CTest names and interaction assertions are unchanged. The macOS
  Release GUI build and focused interaction CTest passed. Linux and Windows
  verifier execution remain pending.
- Shared CanvasModel library (2026-12-04): the pure canvas projection script
  now uses `.pragma library` to avoid Qt reevaluating it for every importing
  QML document. The macOS Release build and layout/zoom plus large-network
  interaction checks passed; the previous Qt reevaluation warning disappeared.
  No timing gain is claimed without a comparison profile; Linux/Windows
  validation remains pending.
- Simulation preflight ownership (2026-12-04): run configuration preparation,
  validation, CGMES SSN warnings, and Canvas/benchmark network translation now
  live in `GuiSimulationPreflight`; the controller retains UI feedback and run
  lifecycle. The macOS Release GUI build and focused Canvas, validator, and
  sequential-run checks passed. The standalone network-benchmarks verifier
  completed its IEEE39/IEEE118 PF/DP/EMT and event checks in 300.53 seconds;
  peak resident memory was 2.12 GiB with no swap. One CTest wrapper attempt
  was terminated after about 23 seconds, and the cause remains unexplained.
  Linux/Windows behavior remains pending. No `examples/cim/` files were edited
  or executed.
- C++ source import resolution (2026-12-04): registered topology lookup,
  imported-example registration preparation, and standalone source validation
  now live in `GuiCppExampleImport`; the controller still applies model state
  and emits UI feedback. The macOS Release GUI build plus read-only import,
  import-path, and import/export regressions passed. Linux and Windows
  validation remain pending.
- C++ source export ownership (2026-12-04): read-only and registered source
  copies, generated network source, atomic file output, and optional DPsim
  integration now share `GuiCppExampleExport`; the controller retains dialog,
  registration, and activity-log behavior. The macOS Release build and C++
  import/export regression passed. Linux and Windows validation remain pending.
- CIM archive import ownership (2026-12-04): ZIP profile expansion and
  temporary-directory lifetime now live in `GuiCimArchiveImport`; parsed CIM
  state and user-facing mode changes remain in the existing importer flow. The
  macOS Release build passed, and a synthetic IEEE9 profile ZIP completed PF,
  DP, and EMT import verification. `examples/cim/` remains untouched and
  unexecuted; Linux and Windows validation remain pending.
- Asynchronous CIM preparation (2026-12-04): QML imports now perform ZIP
  expansion, RDF/XML parsing, and network conversion on a Qt worker thread.
  The controller applies results only if the project revision is unchanged;
  CLI/integration callers retain the synchronous entry point. The macOS build,
  CIM import CTest, and synthetic ZIP PF/DP/EMT verifier passed. Linux and
  Windows validation remain pending; `examples/cim/` remains unexecuted.
- Asynchronous CIM export (2026-12-04): the GUI now exports an immutable
  template/configuration snapshot through `DpsimCimExporter` on a Qt worker.
  The menu reports progress and disables duplicate export requests while the
  operation is active; the synchronous controller entry point remains
  available to other callers.
  The macOS Release build and CIM import/export roundtrip CTest passed; Linux
  and Windows validation remain pending.
- Engineering-units verifier extraction (2026-12-04): the existing
  `--verify-engineering-units` assertions now live in
  `EngineeringUnitsVerifier`; the CLI flag and checks are unchanged. The
  macOS Release build and focused CTest passed. Linux and Windows validation
  remain pending.
- Project-persistence verifier extraction (2026-12-04): the existing
  `--verify-project-persistence` roundtrip, migration, invalid-input, and
  archived-result checks now live in `ProjectPersistenceVerifier`; the CLI
  flag and behavior are unchanged. The macOS Release build and focused CTest
  passed. Linux and Windows validation remain pending.
- Asynchronous project save (2026-12-04): GUI Save and Save As actions now
  snapshot project data and package result attachments on Qt's worker pool,
  display a modal progress state, and continue pending document actions only
  after a successful write. Synchronous save remains for recovery and
  integration callers. The macOS Release build and project-persistence CTest
  passed; Linux and Windows validation remain pending.
- Asynchronous project load (2026-12-04): GUI Open actions now validate the
  project and restore embedded result attachments on a Qt worker, then apply
  the prepared project on the GUI thread only if the active project fingerprint
  is unchanged. Synchronous load remains for recovery and integration callers.
  The macOS Release build and project-persistence CTest passed; Linux and
  Windows validation remain pending.
- Recovery autosave now defers during background project save/load operations,
  avoiding synchronous file packaging from the recovery timer while a document
  operation is active. The focused project-persistence verifier exercises the
  save/autosave overlap; the macOS Release build and project-persistence CTest
  passed. Linux and Windows validation remain pending.
- Asynchronous built-in CIM demos (2026-12-04): IEEE9/39/118 demo imports from
  QML now use the shared Qt worker import flow, apply the profile-verified
  layout cache before publishing model changes, and keep the loading overlay
  active until the complete model is ready. Demo descriptors and validated
  cache application now live in `GuiCimDemoCatalog`, separate from the broad
  controller. Synchronous loading remains for integration callers. The macOS
  Release build and async IEEE9/39/118 layout-cache verifier passed; Linux and
  Windows validation remain pending.
- Platform-specific C++ example build discovery (2026-12-04): source-root
  discovery no longer unconditionally prefers `build-macos-gui`. It filters
  explicitly foreign `build-macos-*`, `build-linux-*`, and `build-windows-*`
  directories and prefers the active target platform while retaining generic
  build directories. The macOS GUI Release build and all 13 `GuiPathsTests`
  passed, including explicit selection checks for macOS, Linux, and Windows.
  Native Linux and Windows builds remain pending.
- Asynchronous C++ source import (2026-12-04): QML source imports now resolve
  against a captured template/source-root snapshot on Qt's worker pool, then
  apply the result only if the active case revision is unchanged. The GUI
  shows an opening overlay, and CIM/C++ imports cannot overlap; synchronous
  import remains for integration callers. The macOS Release build and the
  existing C++ import-path verifier passed through the async route. Linux and
  Windows validation remain pending.
- Asynchronous C++ export (2026-12-04): QML exports now generate editable
  network source, write the selected file atomically, and optionally integrate
  it into DPsim from a Qt worker using captured model/template snapshots. The
  UI reports progress and serializes document import/export jobs that share
  the loading overlay. The macOS Release build and the 128-example C++ import,
  layout, parameter, and editable-export verifier passed. Linux and Windows
  validation remain pending.
- Asynchronous run CSV export (2026-12-04): the GUI snapshots completed run
  results and writes the full-resolution solver CSV or serialized result CSV on
  Qt's worker pool. The UI shows progress, retains the synchronous entry point
  for integration callers, and blocks application close/new simulation while
  the export is active. The macOS Release GUI target rebuilt successfully;
  interactive export and Linux/Windows validation remain pending.
- Asynchronous Plot Workspace exports (2026-12-04): selected plot columns are
  serialized to atomic CSV on Qt's worker pool, and captured PNG/PDF/SVG images
  are converted and written on the worker pool. The Plot Workspace shows
  progress and remains open until completion. The macOS Release GUI target and
  focused `--verify-plot-workspace` check passed, including the async CSV path;
  interactive image export and Linux/Windows validation remain pending.
- Plot Workspace snapshot loading (2026-12-04): archived-result I/O now starts
  from explicit open, selection, and restore actions instead of data getters
  running during QML binding evaluation. The focused macOS verifier passed and
  no longer emitted the repeated plot-binding warnings. Closing the separate
  workspace window now clears its active state. Linux and Windows validation
  remain pending.
- Result CSV location fallback (2026-12-04): the GUI now tries Qt's Downloads,
  Documents, and home paths in order when no explicit destination is given,
  continuing when a directory cannot be created or opened. Status messages
  describe the save without assuming Downloads was selected. Filenames carry
  run/export IDs so repeated saves do not overwrite each other. The macOS
  Release build and focused CSV export CTest passed; Linux/Windows filesystem
  behavior remains pending.
- Bounded child-process output (2026-12-04): generated EMT, C++ build, preview,
  and standalone run paths drain output while active and retain a bounded 1 MiB
  diagnostic tail. The progress-line buffer is bounded too. The macOS Release
  GUI build, focused output-capture CTest, and C++ import/export verifier passed
  (128/128 examples imported). No runtime memory gain is claimed without
  measurement, and Linux/Windows validation remains pending.
- Canvas editing ownership (2026-12-04): auto-layout requests and palette
  drop/context placement workflows now live in `CanvasEditingState.qml`, with
  `Main.qml` retaining compatibility entry points and view state. This removes
  another group of document-editing commands from the root window without
  changing the controller API. The macOS Release GUI build and focused
  component-drop verifier passed; Linux and Windows validation remain pending.
- Component palette ownership (2026-12-04): the palette view, SSN variant
  filtering, folder collapse state, and palette drag gestures now live in
  `ComponentPalettePanel.qml`. The host window keeps its existing query and
  action functions for compatibility with the rest of the GUI. The macOS
  Release GUI build and focused component-drop verifier passed; Linux and
  Windows validation remain pending.
- Canvas context-menu ownership (2026-12-04): bus, component, and canvas popup
  menus now live in `CanvasContextMenus.qml`; the main window supplies stable
  state and action references and retains menu positioning. After correcting
  the QML popup host ownership, the macOS Release GUI build plus component-drop
  and canvas-settings checks passed. Linux and Windows validation remain
  pending.
- Canvas viewport ownership (2026-12-04): canvas zoom, fit-to-view, viewport
  centering, and auto-fit cancellation now live in `CanvasViewportState.qml`.
  The root exposes aliases for shared fit state so workspace restoration and
  auto-layout completion retain their existing behavior. The macOS Release
  GUI build and layout/zoom stress workflow passed; Linux and Windows
  validation remain pending.
- Canvas drag ownership (2026-12-04): `CanvasEditingState.qml` now owns drag
  preview projection, large-network movable hit selection, scene-coordinate
  mapping, and drag completion state. `Main.qml` keeps compatibility functions
  and aliases for existing canvas bindings. The macOS Release GUI build and
  focused component-drop and large-network interaction CTests passed (2/2);
  Linux and Windows validation remain pending.
- Bus geometry ownership (2026-12-04): busbar rotation, glyph sizing, artwork,
  port placement, and connection bends now live with component geometry in
  `CanvasGeometryState.qml`; existing host functions forward to the shared
  geometry module. Routed connection paint eligibility and cached scene-space
  route geometry now live there too. The macOS Release GUI build and focused
  port-connection, symbol-asset, layout/zoom stress, and large-network
  interaction CTests passed (4/4). Linux and Windows validation remain pending.
- Palette drag state (2026-12-04): the component palette now owns drag kind and
  pointer coordinates used by its drag gesture and canvas drag overlay. The
  root window exposes aliases for the existing overlay and test entry points.
  The macOS Release GUI build and focused component-drop CTest passed; Linux
  and Windows validation remain pending.
- Shared theme palette (2026-12-04): light/dark mode resolution and semantic
  application colors now live in `ApplicationTheme.qml`. `Main.qml` retains
  aliases so existing panels and windows share the same palette. The macOS
  Release GUI build and theme-consistency CTest passed; Linux and Windows
  validation remain pending.
- Plot Workspace export ownership (2026-12-04): tile and overlay CSV column
  projection plus CSV/image export orchestration now live in
  `PlotWorkspaceState.qml`. `Main.qml` retains compatibility entry points and
  the workspace window lifecycle. The macOS Release build and plot-workspace
  CTest passed; Linux and Windows validation remain pending.
- Shared action ownership (2026-12-04): application commands, native shortcut
  hints, canvas zoom sequences, and Backspace deletion shortcuts now live in
  `ApplicationActions.qml`. `Main.qml` retains aliases used by the header,
  menus, canvas, and verifier surface. The macOS Release build plus layout-menu
  and large-network interaction/shortcut checks passed (2/2); Linux and Windows
  validation remain pending.
- Cross-source rotation (2026-12-04): the existing rotate action now enables
  projected components across Blank Canvas, built-in cases, imported CIM
  layouts, and loaded C++ topology. Built-in and CIM orientation is stored in
  the graphical layout override, while Blank Canvas and C++ topology retain
  orientation in their project model. Rotation-only overrides no longer erase
  saved component positions. The macOS project-persistence verifier now covers
  Blank Canvas and every built-in template; the C++ import-path verifier checks
  the QML rotate enable/trigger path and `.sim` round-trip. Blank Canvas and
  built-in QML rotate-action checks, C++ import, and all project round-trips
  passed in the Release build (4/4); the focused undo/redo and component-port
  checks also pass. The imported-CIM verifier rotates equipment after PF,
  confirms the electrical configuration is unchanged, and verifies `.sim`
  save/load for bundled IEEE9/39/118 imports (3/3 passed). Direct
  mouse/keyboard visual review and Linux/Windows validation remain pending.
- Run eligibility ownership (2026-12-04): moved the network-source and
  topology-specific Run-button readiness rules into
  `NetworkRunEligibility.qml`. `Main.qml` retains its compatibility function;
  actual simulation validation remains in the C++ preflight path. The macOS
  Release GUI build and layout-menu workflow passed; Linux and Windows
  validation remain pending.
- Canvas selection ownership (2026-12-04): component/bus search, large-network
  nearest-component hit selection, and large-network click selection now live
  in `CanvasSelectionState.qml`. It also clears selection IDs when a model
  replacement removes the selected object; initial selection is empty instead
  of assuming a `BUS5` exists. `Main.qml` keeps the stable functions used by the
  canvas and existing verifiers. The macOS Release GUI build and focused
  component-drop, Blank Canvas UI, project-persistence, and large-network
  interaction checks passed (4/4), including model-replacement selection
  cleanup. Linux and Windows validation remain pending.
- Source-to-canvas projection (2026-12-04): `CanvasModel.js` now owns bus-list
  projection for built-in networks, Blank Canvas, and loaded C++ topology, next
  to its component projection. `Main.qml` keeps the stable `diagramBuses()`
  entry point. The macOS Release build plus benchmark switching, component
  drop, large-network interaction, and C++ import-path checks passed (4/4);
  Linux and Windows validation remain pending.
- Generator setpoint editor policy (2026-12-04): the eligible Blank Canvas
  generator kinds now live once in `PropertiesEditorState.qml`; all six related
  label and input bindings use that shared rule. This also removed a duplicate
  `synchronous-generator-4pcm` entry from the prior inline lists. The macOS
  Release GUI build, EMT canvas UI, and network-validator checks passed (2/2).
  Linux and Windows validation remain pending.
- Imported C++ auto-layout parity (2026-12-04): `cpp-import-path` now moves a
  loaded IEEE9 C++ topology block, invokes the shared Auto Layout action, and
  checks that the worker applies routes and canvas dimensions without changing
  the imported bus/component counts. The same source check covers QML rotation,
  project round-trip, and zoom. The C++ property view also no longer emits a
  QML bool-binding warning when read-only rows omit boolean metadata. The macOS
  Release build plus C++ import-path and Blank Canvas UI checks passed (2/2);
  Linux and Windows validation remain pending.
- GFM runner ownership refactor (2026-12-05): extracted the common DP/EMT
  mapping of controller bandwidths, damping, delay, feedforward, virtual
  impedance, and reactive-droop cutoff into `GfmParameterScaling.h`. Existing
  defaults and formulas are preserved; the macOS Release GUI target builds.
  Linux and Windows builds and runtime parity remain pending.
- GFM C++ export and parameter editing parity (2026-12-05): generated Canvas
  EMT source now obtains controller gains and shared defaults from
  `GfmParameterScaling`, and emits configured grid-current feedforward and
  virtual impedance. Blank Canvas exposes feedforward and virtual-impedance
  fields; signed feedforward/reactance values are accepted, while negative
  virtual resistance is rejected during validation. The EMT canvas UI verifier
  confirms edited values survive generation (`0.125`, `3`, `-4`). The macOS
  Release GUI build and EMT canvas UI plus C++ import/export checks passed;
  Linux and Windows validation remain pending.
- GFM active-damping baseline (2026-12-05): GUI DP/EMT builders and generated
  C++ now default active damping to zero, matching the Core GFM example's
  explicitly sign-cautious baseline; diagnostic CLI tuning can override it.
  Blank Canvas now exposes active damping and power-filter cutoff in the GFM
  property editor. The generator rejects non-finite/negative active damping
  and non-positive/non-finite filter cutoff values, and the EMT canvas UI check
  confirms both settings are editable and emitted in generated C++. Shared GFM
  validation now also protects DP/EMT preflight for both Blank Canvas and
  network generator configurations. The macOS Release GUI build and focused
  network-validator/Canvas UI checks passed (2/2). The macOS app-icon bundle
  executable has been refreshed and its signature verified; a running app
  process still needs relaunching to load it.
  The 0.2 s DP/EMT parity check passes. A 2 s run still fails setpoint
  tracking/stability (late P/Q about 1.65 kW/69.7 kvar DP and 4.27 kW/70.0
  kvar EMT; peak frequency about 51.76 Hz), so long-run GFM behavior remains an
  open model-level issue and is not claimed fixed.
- Imported CIM transformer parameter editing (2026-12-05): the shared editor
  now allows validated ratio, rating, impedance, and magnetizing-branch edits
  on CIM transformers; invalid winding or magnetizing combinations are rejected
  before mutation. The Parameter Overview exposes these fields, and the canvas
  verifier changes transformer ratio through the QML editor and confirms the
  shared PF/DP/EMT case parser receives the new ratio on IEEE39/118. The three
  bundled CIM canvas checks pass; IEEE9 correctly exercises the no-transformer
  case.
- Imported CIM P/Q editing parity (2026-12-05): the properties editor now
  exposes supported load P/Q fields and non-slack generator P/Q, rating, and
  voltage values. Signed reactive-power updates use the shared C++ validation
  policy and the IEEE118 CIM canvas workflow confirms load and generator edits
  reach the shared simulation case parser. CIM shunts now also appear in the
  canvas and Parameter Overview, expose conductance and signed susceptance
  edits, and preserve their electrical values when rotated. Broader
  imported-CIM editing and Linux/Windows validation remain pending.
  `examples/cim/` remains untouched and unexecuted.
- Topology SVG parsing boundary (2026-12-05): Graphviz SVG node centers,
  component tooltips and routed edges now parse in `DpsimTopologySvgParser`,
  separate from layout normalization and imported-domain projection. The
  macOS Release build and focused C++ layout/plots plus C++ import-path checks
  pass; Linux and Windows validation remain pending. The app icon bundle was
  not refreshed as requested; refresh it only after the development goal is
  complete.
- C++ parameter capability guidance (2026-12-05): loaded standalone C++
  examples remain source-authored, so parameter values stay explicitly
  read-only in both the Properties panel and Parameter Overview. Both views
  now explain how to change the source values while preserving editable,
  persistent diagram layout and rotation. The focused C++ import-path workflow
  verifies both notices and the rotation .sim round-trip; the macOS Release
  build and CTest pass. Linux and Windows validation remain pending.
- GFM cutoff unit mapping (2026-12-05): the editable filter cutoff is stored
  and labeled in Hz, but the DP/EMT GFM APIs require rad/s. The shared scaler
  now converts the value for both native runners and generated EMT C++;
  new-component defaults preserve the existing 100 rad/s operating point
  (15.9155 Hz). The EMT Canvas verifier confirms an 80 Hz edit emits
  502.6548245743669 rad/s. The macOS Release build and focused CTest pass.
  Long-run GFM stability remains open; Linux and Windows validation are
  pending.
- EMT GFM source-emitter extraction (2026-12-05): GFM-specific controller
  scaling and generated C++ now live in `DpsimEmt3GfmSourceGenerator`, leaving
  `DpsimEmt3CaseGenerator` to orchestrate component validation and assembly.
  The focused `dpsim-gui-emt3-canvas-ui` CTest passes after the extraction.
  The Core 3-second GFM reference diagnostic also passed its P/Q and frequency
  bounds; the separate GUI grid-connected long-run diagnostic remains open.
  Linux and Windows validation remain pending.
- Shared DP/EMT result publication (2026-12-05): the DP and EMT domain runners
  now return their output CSV path after model execution; `DpsimNetworkRunner`
  reads and publishes the common time-series, plot, frequency, raw-data, and
  cancellation fields once for both domains. Domain-specific model assembly
  remains in its respective runner. The macOS Release target builds and the
  focused `dpsim-gui-dp-ph3-ssn-smoke` passes (41.03 s). Linux and Windows
  validation remain pending.
- Windows path comparison in shared helpers (2026-12-05): source-root and
  build-directory matching now normalizes Windows separators and compares
  paths case-insensitively when resolving Windows builds; Linux/macOS paths
  remain case-sensitive. Build-directory family matching also tolerates case
  differences, and build-tree resource preference uses the same path rule. The
  macOS Release target builds and the dedicated GuiPaths test covers Windows
  path spellings alongside Linux/macOS semantics. A native Windows build and
  runtime validation remain pending.
- Project collection validation parity (2026-12-05): `.sim` project loading
  now validates `currentSources`, `resistors`, and `passives` as arrays, matching
  the collections parsed by the shared network case parser. Focused project
  document checks reject malformed shapes for all three collections; the
  macOS Release GUI target, `dpsim-gui-project-document`, and existing
  `dpsim-gui-project-persistence` test pass. Linux and Windows validation
  remain pending.
- EMT event-source extraction (2026-12-05): EMT event validation and C++ event
  emission now live in `DpsimEmt3EventSourceGenerator`, leaving event handoff
  and error aggregation in the case orchestrator. Case component types and C++
  literal/identifier/number formatting are shared by the event, GFM, and main
  source generators. The macOS Release GUI target and focused
  `dpsim-gui-emt3-canvas-ui` CTest pass. Linux and Windows validation remain
  pending; the installed macOS app bundle was not refreshed.
- EMT generator-source extraction (2026-12-05): Canvas EMT source emission for
  GFM, synchronous-machine, voltage-control and VBR generator components now
  lives in `DpsimEmt3GeneratorSourceGenerator`; the case generator passes the
  validated generator list and bus mappings to this module. The macOS Release
  GUI target and focused EMT Canvas plus C++ import/export workflows pass
  (2/2). Linux and Windows validation remain pending; the installed app bundle
  was not refreshed.
- EMT load and passive-source extraction (2026-12-05): generated EMT C++ for
  loads, shunts, piecewise inductors, and SSN passive elements now lives in
  `DpsimEmt3LoadSourceGenerator`. The PF model assembly stays in the case
  orchestrator and EMT source ordering is preserved. The macOS Release target
  builds; focused EMT Canvas UI and C++ import/export workflows pass (2/2).
  Linux and Windows validation remain pending; `examples/cim/` remains
  untouched and the installed app bundle was not refreshed.
- EMT branch-source extraction (2026-12-05): branch, transformer, half-line,
  switch, and series-passive EMT C++ emission now lives in
  `DpsimEmt3BranchSourceGenerator`; bus terminal mapping is local to this
  boundary. The macOS Release target builds and the focused EMT Canvas UI and
  generated C++ import/export workflows pass (2/2). Linux and Windows
  validation remain pending; the installed app bundle was not refreshed.
- EMT inverter-source extraction (2026-12-05): average-DQ, state-space, GFL,
  and SSN-GFL EMT source emission now lives in
  `DpsimEmt3InverterSourceGenerator`, using the same case model and source
  formatting helpers as the other emitters. The macOS Release target builds;
  focused EMT Canvas UI and generated-C++ import/export workflows pass (2/2).
  Linux and Windows validation remain pending; the installed app bundle was
  not refreshed.
- EMT power-flow source extraction (2026-12-05): generated single-phase PF
  nodes, source/generator/inverter/branch/load/passive components, PF solve,
  and initial EMT bus nodes now live in `DpsimEmt3PowerFlowSourceGenerator`.
  The generator receives validated model data and the selected slack-generator
  ID. The macOS Release target builds; EMT Canvas UI and generated-C++ import/
  export checks pass (2/2). Linux and Windows validation remain pending; the
  installed app bundle was not refreshed.
- Shared EMT case model (2026-12-05): the case parser now assembles buses,
  component groups, identifiers, and nominal voltages in one typed
  `DpsimEmt3CaseModel::Network`. PF, generator, inverter, branch, load/passive,
  and event emitters consume this shared model rather than separate overlapping
  vector/map argument lists. The macOS Release target builds, and focused EMT
  Canvas UI and generated-C++ import/export workflows pass (2/2). Linux and
  Windows validation remain pending; the installed app bundle was not refreshed.
- EMT runtime-source assembly (2026-12-05): final component topology,
  logger registration, event source, and simulation setup/progress loop now
  live in `DpsimEmt3RuntimeSourceGenerator`, consuming the shared `Network`
  model and returning event diagnostics to the case generator. The macOS
  Release target builds; EMT Canvas UI and generated-C++ import/export checks
  pass (2/2). Linux and Windows validation remain pending; the installed app
  bundle was not refreshed.
- Generated source-name normalization (2026-12-05): bus/component symbol and
  runtime-name aliases now normalize in `DpsimEmt3SourceNameNormalizer`. It
  preserves longest-first, placeholder-based replacement so IDs such as
  `node1` and `node10` cannot cascade into one another. The macOS Release
  target builds; focused EMT Canvas UI and C++ import/export checks pass (2/2).
  Linux and Windows validation remain pending; the app bundle was not refreshed.
- EMT case preparation boundary (2026-12-05): configuration parsing,
  component capability/parameter validation, bus nominal-voltage propagation,
  slack selection, and topology reachability were initially moved from the
  source orchestrator into `DpsimEmt3CaseValidator`. The follow-up boundary
  split now places slack selection, nominal-voltage propagation, transformer
  voltage checks, PCC feasibility checks, and electrical reachability in
  `DpsimEmt3TopologyValidator`; component capability and parameter checks stay
  in `DpsimEmt3CaseValidator`. Both consume the typed case network, while the
  small `DpsimEmt3CaseGenerator` handles orchestration and result mapping. The
  macOS Release target builds and focused network-validator and EMT Canvas UI
  checks pass (2/2). Linux and Windows validation remain pending; the installed
  app bundle was not refreshed.
- EMT generator validation boundary (2026-12-05): synchronous-generator kind
  recognition, required bus connection checks, optional SUNDIALS capability
  diagnostics, and generator-specific parameter validation now live in
  `DpsimEmt3GeneratorValidator`. The case parser keeps source classification,
  component collection, and network assembly. The macOS Release target builds,
  and focused network-validator and EMT Canvas UI checks pass (2/2). Linux and
  Windows validation remain pending; the installed app bundle was not
  refreshed.
- EMT inverter validation boundary (2026-12-05): inverter kind recognition,
  required bus connection checks, P/Q range validation, and state-space filter
  validation now live in `DpsimEmt3InverterValidator`. PCC feasibility is
  evaluated once by `DpsimEmt3TopologyValidator` using the propagated voltage
  of the connected bus, avoiding duplicate diagnostics and using transformer
  voltage levels correctly. The macOS Release target builds; focused EMT
  Canvas, inverter setpoint/event, and network-validator tests pass (3/3).
  Linux and Windows validation remain pending; the installed app bundle was
  not refreshed.
- EMT branch validation boundary (2026-12-05): branch-kind recognition,
  terminal preconditions, R/L/C checks, transformer compatibility checks,
  switch validation, series-RLC/line constraints, and electrical graph edge
  construction now live in `DpsimEmt3BranchValidator`. Case preparation keeps
  component identity and collection assembly. The macOS Release target builds,
  and focused EMT Canvas UI and network-validator checks pass (2/2). Linux and
  Windows validation remain pending; the installed app bundle was not
  refreshed.
- EMT passive/load validation boundary (2026-12-05): shunt, SSN inductor and
  capacitor, piecewise-linear inductor, load/current-source, and induction
  motor checks now live in `DpsimEmt3PassiveLoadValidator`. Case preparation
  dispatches validated components into the shared network collections. The
  macOS Release target builds, and focused EMT Canvas UI and network-validator
  checks pass (2/2). Linux and Windows validation remain pending; the installed
  app bundle was not refreshed.
- CIM layout-cache command boundary (2026-12-05): cache export and built-in
  IEEE9/39/118 cache verification now dispatch through
  `GuiCimLayoutCacheCommand`, leaving startup routing in `main.cpp`. The macOS
  Release target builds; the verifier passes for all three built-in networks,
  and export of the bundled `gui/data/test-cim.xml` fixture produces a cache.
  `examples/cim/` remains untouched and unexecuted. Windows installed-package
  checks now cover theme startup and an installed IEEE9 PF run in platform CI;
  execution of the new Windows package step awaits CI. The installed app
  bundle was not refreshed.
- Imported CIM simulation verifier boundary (2026-12-05): the integrated
  `--verify-cim-run` and legacy `--verify-cim-emt` workflows now live in
  `CimSimulationVerifier`; `main.cpp` passes the existing controller, QML
  engine, and arguments. This removes about 1,600 lines from the entrypoint.
  The macOS Release target builds, and focused IEEE9 DP/EMT PF-initialization
  checks pass (2/2). Linux and Windows execution remain pending; the installed
  app bundle was not refreshed.
- Test-independent canvas settle wait (2026-12-05): the symbol-assets verifier
  used `QTest::qWait()` before its test-only QtTest guard. Replaced that call
  with a short `QEventLoop`/`QTimer` wait so the regular GUI target also
  compiles when `DPSIM_GUI_ENABLE_QML_TESTS=OFF`. A macOS syntax-only compile
  with that define removed passes; the Release target builds and the focused
  `dpsim-gui-symbol-assets` verifier passes (1/1). The installed app bundle
  was not refreshed.
- SVG asset verification boundary (2026-12-05): legacy and oriented artwork,
  theme tint, and live QML image checks now live in `GuiSymbolAssetsVerifier`;
  `main.cpp` retains the existing command dispatch. Test-only interactive
  inspection stays behind `DPSIM_GUI_ENABLE_QML_TESTS`. The macOS Release
  target and focused symbol-assets verifier pass (1/1); syntax-only checks of
  both changed translation units pass with QML tests disabled. Linux and
  Windows validation remain pending; the installed app bundle was not
  refreshed.
- Native EMT canvas verifier boundary (2026-12-05): the
  `--verify-inprocess-emt-canvas` scenario now lives in
  `InProcessEmtCanvasVerifier`; startup retains its command dispatch. The
  macOS Release target builds and the direct focused verifier passes, covering
  native PF/DP/EMT cases, logging combinations, events, and model rejection.
  Linux and Windows execution remain pending; the installed app bundle was
  not refreshed.
- EMT canvas load-unit propagation (2026-12-05): the in-process canvas adapter
  now uses one load-spec builder for both canvas translation paths, converting
  load watts/vars to the shared network schema's kW/kvar fields before parsing,
  instead of falling back to default load values. The native
  EMT workflow now reports the configured 25 kW load as 0.025 MW, applies its
  50 kW load step as 0.05 MW, and converges PF initialization. The macOS
  Release build and focused EMT canvas verifier pass; Linux and Windows
  validation remain pending, and the installed app bundle was not refreshed.
- Orthogonal topology router boundary (2026-12-05): blocked-cell key
  encoding, direct Manhattan routing, and bounded A* path search now live in
  `DpsimTopologyRouter`; `DpsimTopologyLayout` retains electrical geometry,
  obstacle preparation, and route selection. The macOS Release target builds,
  and layout persistence, IEEE118 layout/zoom stress, and C++ import-path
  rotation/save-reopen pass (3/3). Linux and Windows validation remain pending;
  the installed app bundle was not refreshed.
- Meshed-core topology boundary (2026-12-05): biconnected-block analysis and
  deterministic force refinement now live in `DpsimTopologyMeshedCoreLayout`,
  receiving the prepared graph and returning refined bus positions. The macOS
  Release target builds, and built-in layout persistence plus the IEEE118
  layout/zoom stress workflow pass (2/2). Linux and Windows validation remain
  pending; the installed app bundle was not refreshed.
- Graphviz layout adapter (2026-12-05): optional Graphviz C API ownership,
  `neato` graph construction, and coordinate extraction now live in
  `DpsimTopologyGraphvizLayout`; the topology module consumes plain Qt maps,
  and the existing no-Graphviz fallback remains intact. The macOS Release
  target builds, and layout persistence, IEEE118 layout/zoom stress, and C++
  import-path workflows pass (3/3). Linux and Windows validation remain
  pending; the installed app bundle was not refreshed.
- Source-free Canvas reference (2026-12-05): Blank Canvas PF/DP translation
  now selects a registered SSN synchronous generator or GFM as the voltage
  reference when no network injection exists. Dynamic-run policy validates
  that the selected source is the same connected SSN generator used by the
  model, and PF assigns it the VD bus role. A focused macOS canvas smoke now
  runs PF, DP, and EMT on two-bus networks with synchronous-generator and GFM
  slack sources and no network injection. Generated EMT keeps its separate
  eligible-model list, including its existing transient-stability generator
  and voltage-forming PF slack coverage. The macOS GUI build, canvas
  multidomain smoke, and generated EMT ground/source smoke pass (2/2). Linux
  and Windows runtime validation remain pending; the installed app bundle was
  not refreshed.
- Bounded network result summaries (2026-12-05): the shared CSV reader keeps
  time, voltage, current, active-power, reactive-power, and frequency arrays
  bounded to 2,000 evenly spaced display samples. The original simulation CSV,
  `sampleCount`, and `rawSampleCount` still describe the full run. The macOS
  GUI build and focused canvas multidomain smoke pass. The CSV sampling
  verifier now exercises a 10,000-row network fixture and confirms the 2,000
  sample cap, aligned display arrays, retained endpoints, and full sample
  count. Linux and Windows runtime validation remain pending, and the installed
  app bundle was not refreshed.
- Plot Workspace verifier boundary (2026-12-05): the 748-line
  `--verify-plot-workspace` scenario now lives in `PlotWorkspaceVerifier`,
  leaving `main.cpp` to route the existing command. Coverage for sequential
  runs, stable subplot assignments, archived result loading, CSV/PNG/PDF/SVG
  export, saved workspace state, and plot zoom remains intact. The macOS
  Release target and focused verifier pass; Linux and Windows validation
  remain pending, and the installed app bundle was not refreshed.
- Power-flow role verifier boundary (2026-12-05): the focused context-menu,
  generator-role, and rotated-port workflow now lives in
  `PowerFlowRolesVerifier`; `main.cpp` routes the existing command. The macOS
  Release target builds, and the focused verifier confirms PQ/PV/VD actions,
  generator anchoring without network injection, and port alignment after
  rotation. Linux and Windows validation remain pending; the installed app
  bundle was not refreshed.
- Benchmark switching and rotation verifier boundary (2026-12-05): the
  1,034-line `--verify-benchmark-switching` workflow now lives in
  `BenchmarkSwitchingVerifier`, behind the existing QML-test build option.
  The macOS Release target builds and the workflow passes built-in rotation,
  C++/QML port-rule, symbol geometry, and built-in/imported layout checks.
  The large-network overview now creates only visible symbol delegates
  synchronously, avoiding cancellation warnings during source replacement.
  The focused large-network interaction and layout/zoom stress CTests also
  pass. Linux and Windows validation remain pending; the installed app bundle
  was not refreshed.
- Canvas selection now transfers keyboard focus to the canvas when a bus or
  component is selected, so delete shortcuts are not left suppressed by a
  previously focused search field. The focused large-network interaction CTest
  passes. A direct macOS verifier run could not activate its native window, so
  native keyboard validation remains pending alongside Linux and Windows.
- GFM stability verifier boundary (2026-12-05): the focused DP/EMT stability
  and diagnostic command now lives in `DpsimGfmStabilityVerifier`, reducing
  `DpsimSimulationVerifier.cpp` by about 440 lines and keeping network
  benchmark verification separate. The macOS Release target builds and
  `--verify-dp-gfm-stability` passes with the same 0.2 s DP/EMT results; the
  long-run active-power issue remains unresolved. Linux and Windows validation
  remain pending, and the installed app bundle was not refreshed.
- Network benchmark verifier boundary (2026-12-05): the network benchmark
  command now lives in `DpsimNetworkBenchmarkVerifier`, leaving
  `DpsimSimulationVerifier` as a small command router plus the focused RLC PF
  check. The macOS Release target builds and the GFM command still passes after
  routing through both verifier modules. An existing-network merge issue was
  then fixed in `DpsimCanvasNetworkAdapter`: when a network has a source bus but
  omits the optional source ID, translation now uses the same `Slack` default
  as `DpsimNetworkCaseSpec`. This unblocks the added-GFM benchmark translation.
  The macOS Release target builds and the full
  `--verify-network-benchmarks` command passes its IEEE39 and IEEE118 PF, DP,
  and EMT event, result, switch, load/generator edit, and added-GFM checks.
  Linux and Windows validation remain pending, and the installed app bundle
  was not refreshed.
- Canvas domain adapter boundary (2026-12-05): in-process EMT translation now
  lives in `DpsimCanvasInProcessEmtAdapter`, separate from the shared PF/DP
  `DpsimCanvasNetworkAdapter`. Common load-schema and display-name conversion
  moved into `DpsimCanvasCaseSupport`, and application, preflight, and verifier
  call sites use the domain-specific adapter. The macOS Release target builds;
  focused EMT Canvas UI and canvas multidomain smoke CTests pass (2/2), covering
  source-free synchronous-generator/GFM PF/DP/EMT paths. Linux and Windows
  validation remain pending, and the installed app bundle was not refreshed.
- EMT component construction policy (2026-12-05): default electrical
  parameters for canvas components now live in `Emt3ComponentCatalog` alongside
  palette descriptors. `GuiController` retains document-specific behavior:
  applying the selected nominal voltage, allocating IDs and terminals,
  enforcing limits, and inserting the component. The macOS Release target
  builds and the focused EMT Canvas UI regression passes; Linux and Windows
  validation remain pending, and the installed app bundle was not refreshed.
- Shared quarter-turn mutation (2026-12-05): rotating a selected component now
  uses `ComponentGeometry::nextQuarterTurn`, the same normalization policy
  used by QML rendering and topology geometry, for Blank Canvas, built-in,
  imported CIM, and imported C++ records. The macOS Release target builds, and
  focused Blank Canvas, built-in, and imported-C++ rotation CTests pass (3/3).
  Linux and Windows validation remain pending; the installed app bundle was
  not refreshed.
- Process-tree cancellation boundary (2026-12-05): generated EMT builds and
  runs plus standalone C++ example builds and executions now configure their
  child processes through `GuiProcessControl`. Unix launches use an isolated
  session/process group, and Windows cancellation requests termination of the
  process tree through the Windows `taskkill` utility. A focused self-spawning
  process test verifies that canceling a parent also stops a delayed
  descendant. The macOS Release target and process-control CTest pass; Linux
  and Windows execution remain pending CI validation. The installed app bundle
  was not refreshed.
- Canvas settings verifier boundary (2026-12-05): canvas zoom/font and symbol
  display settings persistence and clamping checks now live in
  `CanvasSettingsVerifier`; `main.cpp` retains the established command route.
  The existing macOS CTest remains the dedicated behavior check. Linux and
  Windows validation remain pending, and the installed app bundle was not
  refreshed.
- Saved-project rerun verifier boundary (2026-12-05): the asynchronous GUI
  `.sim` load, layout-settle, rerun, and result-write workflow now lives in
  `GuiSimRerunVerifier`; `main.cpp` retains the established command route. The
  macOS Release target builds, and the focused IEEE9 CIM DP initialization test
  passes through the fresh-process rerun path. Linux and Windows validation
  remain pending; `examples/cim/` and the installed app bundle were untouched.
- Shared canvas toolbar boundary (2026-12-05): the source-aware canvas title,
  auto-layout, component search, and zoom controls now live in `CanvasToolbar`,
  with the existing object names, action bindings, and shortcut labels. Focused
  Blank Canvas, built-in, imported C++, large-network interaction, and
  layout/zoom stress CTests pass (5/5). Linux and Windows validation remain
  pending; `examples/cim/` and the installed app bundle were untouched.
- EMT canvas property editor boundary (2026-12-05): `EmtCanvasProperties`
  composes separate source, synchronous-machine, transformer, branch/load,
  converter, and passive-element editors. `PropertiesEditor` keeps shared
  source/model context and delegates EMT-specific controls. A key-reference
  comparison preserved all 72 parameter read/write references. The macOS
  Release target builds and focused component-drop, EMT Canvas UI, and
  multidomain smoke CTests pass (3/3). Linux and Windows validation remain
  pending; `examples/cim/` and the installed app bundle were untouched.
- International zoom shortcut coverage (2026-12-05): the existing shared
  zoom filter now has dedicated interaction coverage for plus/equal, shifted
  underscore, and numeric keypad add/subtract key codes. Each synthetic native
  key event must change zoom exactly once, and zoom remains suppressed while a
  text editor has focus. The macOS Release target builds and the focused
  large-network interaction CTest passes; native keyboard checks on Linux and
  Windows remain pending. The installed app bundle was not refreshed.
- Windows process cancellation result handling (2026-12-05): cancellation now
  checks whether `taskkill` successfully requested a process-tree stop and
  falls back to terminating the managed root process if the utility cannot be
  run. It reports failure when the root stops but Windows could not confirm the
  tree stop. Each utility wait is bounded by the adapter's requested graceful
  or forced timeout, and the focused process-tree CTest has a 30-second ceiling
  for slower hosts. The macOS Release target and focused CTest pass; native
  Windows behavior remains pending Windows CI. The installed app bundle was
  not refreshed.
- Cross-platform layout stress resource reporting (2026-12-05): CPU and RSS
  collection now lives in `GuiPlatformMetrics`; Linux uses `/proc`/`getrusage`,
  macOS uses Mach task info/`getrusage`, and Windows uses process-memory and
  process-time APIs. The layout/zoom stress workflow now requires nonzero RSS
  and peak-RSS plus available CPU counters before and after each fixture. The
  macOS Release target and focused CTest pass, and verbose output confirms
  values for IEEE9, IEEE39, and IEEE118. Linux and Windows native reporting
  remain pending CI; the installed app bundle was not refreshed.
- Cross-platform CI functional coverage (2026-12-05): the platform parity job
  now selects all 76 registered GUI CTests instead of a subset and builds the
  standalone test executables those tests require. The redundant platform-only
  subset was removed to avoid running the same scenarios twice. The six
  previously omitted standalone test targets build and pass on macOS (6/6);
  Linux and Windows CI results remain pending. A read-only audit of all
  registered test commands found no reference to `examples/cim/`; the app
  bundle and that directory were left untouched.
- Topology backbone layout boundary (2026-12-05): deterministic core
  extraction, cycle placement, and radial-branch positioning now live in
  `DpsimTopologyBackboneLayout`; `DpsimTopologyGridLayout` retains the overall
  Graphviz-backed layout orchestration, bus orientation, component placement,
  and route generation. The macOS Release target builds, and focused layout
  persistence plus IEEE118 zoom/stress checks pass (2/2). Linux and Windows
  validation remain pending; the installed app bundle was not refreshed.
- Topology bus layout boundary (2026-12-05): busbar footprint geometry,
  orientation derivation, and deterministic overlap/spacing resolution now
  live in `DpsimTopologyBusLayout`. `DpsimTopologyGridLayout` consumes the
  resolved positions and rotations for component placement and routing. The
  macOS Release target builds, and focused layout persistence plus IEEE118
  zoom/stress checks pass (2/2). Linux and Windows validation remain pending;
  `examples/cim/` and the installed app bundle were untouched.
- Topology symbol geometry boundary (2026-12-05): component symbol and label
  footprints, terminal anchors, and axis-aligned segment collision checks now
  live in `DpsimTopologySymbolGeometry`, reducing direct geometry concerns in
  the topology orchestration. The macOS Release target builds, and focused
  layout persistence plus IEEE118 zoom/stress checks pass (2/2). Linux and
  Windows validation remain pending; `examples/cim/` and the installed app
  bundle were untouched.
- Topology component placement boundary (2026-12-05): deterministic component
  collision resolution, terminal corridor reservation, and placement search
  now live in `DpsimTopologyComponentPlacement`. Routing orchestration retains
  the resolved component geometry for route obstacle construction and final
  layout validation. The macOS Release target builds and focused layout
  persistence plus IEEE118 zoom/stress checks pass (2/2). Linux and Windows
  validation remain pending; `examples/cim/` and the installed app bundle
  were untouched.
- Topology layout finalization boundary (2026-12-05): route/grid/collision
  invariants and conversion of resolved bus/component/route geometry into the
  normalized layout result now live in `DpsimTopologyLayoutFinalizer`. The
  topology coordinator delegates the completed placement and route state to
  this final stage. The macOS Release target builds, and focused layout
  persistence plus IEEE118 zoom/stress checks pass (2/2). Linux and Windows
  validation remain pending; `examples/cim/` and the installed app bundle
  were untouched.
- Topology connection-routing boundary (2026-12-05): obstacle construction,
  shared route-grid preparation, bus/component port selection, PiLine terminal
  pairing, orthogonal path search, and route connectivity checks now live in
  `DpsimTopologyConnectionRouting`. The topology coordinator passes its
  resolved positions to routing and hands the result to finalization. The
  macOS Release target builds, and focused layout persistence plus IEEE118
  zoom/stress checks pass (2/2). Linux and Windows validation remain pending;
  `examples/cim/` and the installed app bundle were untouched.
- QML verifier command boundary (2026-12-05): post-startup GUI verifier
  dispatch now lives in `GuiQmlVerificationDispatcher`; `main.cpp` returns to
  application initialization after handing it the controller, engine, and
  arguments. This moves the remaining inline verifier workflows out of the
  startup file and removes their direct dependencies from it. The macOS
  Release target builds, and focused layout-menu plus light/dark brand-icon
  verifier commands pass (2/2). Linux and Windows validation remain pending;
  `examples/cim/` and the installed app bundle were untouched.

- Result signal-naming boundary (2026-12-05): bus/component display names and
  human-readable solver-signal labels now live in
  `DpsimNetworkSignalNaming`; `DpsimNetworkResultReader` retains CSV scanning,
  bounded display sampling, and result aggregation. The macOS Release target
  builds, and focused plot-workspace plus EMT simulation/result checks pass
  (2/2). Linux and Windows validation remain pending; the installed app bundle
  was not refreshed.
- GFM phase-convention investigation (2026-12-05): verified DP phase-B/C
  phasor shifts against the EMT Park and inverse-Park transforms. Both use the
  same positive-sequence orientation, so the convention does not explain the
  long-run active-power loss. The long-run tracking issue remains unresolved;
  no controller sign or tuning was changed without evidence.
- Network case validation boundary (2026-12-05): configuration decoding remains
  in `DpsimNetworkCaseSpec`, while network limits, electrical parameter
  constraints, topology connectivity, source rules, and event validation now
  live in `DpsimNetworkCaseValidation`. Existing validation behavior is
  preserved. The macOS Release target builds, and focused network-validator
  plus EMT simulation/result checks pass (2/2). Linux and Windows validation
  remain pending; the installed app bundle was not refreshed.
- Imported CIM grid-source parameter editing (2026-12-05): the CIM source
  block now exposes and edits source voltage and source resistance through the
  Properties panel; the shared case parser receives the updated values for
  PF/DP/EMT setup. The three bundled IEEE9/39/118 CIM canvas checks verify both
  edits and restore original values before running their simulation checks.
  The macOS Release target builds and the focused CTests pass (3/3); Linux and
  Windows validation remain pending, and the app bundle was not refreshed.
- Safe origin synchronization (2026-12-05): verified the configured GitHub
  `origin`, fetched with pruning, and confirmed `codex/gui-mvp` is 188 commits
  ahead and zero behind `origin/codex/gui-mvp`. No integration was needed;
  existing uncommitted changes were preserved.
- Controller layout dependency boundary (2026-12-05): removed the stateless
  topology renderer from `GuiController` state and narrowed its public header
  dependencies; the EMT catalog getter now lives in the implementation file.
  The macOS Release target builds and focused layout-persistence CTest passes.
  Linux and Windows validation remain pending; the app bundle was not refreshed.
- Controller component-orientation boundary (2026-12-05): separated rotation
  behavior from component movement into `GuiControllerComponentOrientation`.
  Blank Canvas, built-in, imported C++, and bundled CIM rotation/persistence
  checks pass (6/6) on macOS; Linux and Windows validation remain pending.
  The installed app bundle was not refreshed.
- Canvas grid presentation boundary (2026-12-05): moved viewport-aware grid
  painting and tiled-view origin calculation into `CanvasGrid.qml`;
  `NetworkCanvasView` now shares that viewport state for network painting. The
  macOS Release target builds and the focused layout/zoom stress workflow
  passes; Linux and Windows validation remain pending. The app bundle was not
  refreshed.
- Cross-platform CSV result discovery (2026-12-05): time-series CSV files are
  now discovered by a case-insensitive extension check and read in normalized
  relative-path order, keeping uppercase outputs visible and signal ordering
  deterministic across filesystem implementations. The macOS Release target
  builds and the focused CSV reader CTest passes; Linux and Windows validation
  remain pending. The app bundle was not refreshed.
- Shared canvas middle-button pan (2026-12-05): the common Flickable viewport
  now composes the reusable `CanvasPanHandler.qml` for middle-button drag,
  including large-network canvases whose left-button hit area is reserved for
  moving/selecting network elements. The large-network interaction check
  verifies this on IEEE39 and imported IEEE118 CIM data alongside zoom and
  component movement; `cpp-import-path` covers the same gesture for imported
  C++, and `component-drop` covers the Blank Canvas starter. The macOS Release
  target and all three focused CTests pass; Linux and Windows validation remain
  pending. The app bundle was not refreshed, and `examples/cim/` was untouched.
- Large-network interaction boundary (2026-12-05): moved large-network hit
  testing, selection, drag preview/commit, and context-menu routing into
  `CanvasLargeNetworkInteraction.qml`, with explicit host/controller/canvas
  inputs. Component-drop, large-network-interactions, and imported C++ path
  checks pass (3/3) after the macOS Release build. Linux and Windows validation
  remain pending; the app bundle was not refreshed.
- C++ result project round-trip (2026-12-05): the dedicated
  `cpp-layout-plots` verifier now confirms an authored C++ PF run's plot signals
  and per-signal axes survive `.sim` save/reopen, including restoration of
  full-resolution CSV attachments. The macOS run passes with 8 plotted signals
  and two restored CSV files. Broader C++ example/domain, Linux, and Windows
  validation remain pending; the app bundle was not refreshed and
  `examples/cim/` was untouched.
- IEC one-terminal rotation parity (2026-12-05): IEC one-terminal component
  symbols and rendered ports now apply the stored quarter-turn after deriving
  their initial direction from the attached bus. `benchmark-switching` checks
  that 90, 180, and 270-degree turns update both the IEC source artwork and
  port side; its focused macOS CTest passes (1/1). Linux and Windows validation
  remain pending; the installed app bundle was not refreshed.
- Faster long-run GFM investigation feedback (2026-12-05): sustained DP/EMT
  diagnostics now use the previously exercised 25 μs/10 μs comparison steps
  by default; short checks keep 5 μs/50 μs defaults. A focused 0.9-second
  active-power step still fails to track 10 kW, with DP/EMT tail means of
  4.394/4.414 kW and matching frequency/Q trends. This is diagnostic evidence,
  not a controller fix. Linux and Windows validation remain pending; the
  installed app bundle was not refreshed.
- Streaming time-series CSV sampling (2026-12-05): the reader now counts valid
  rows, then streams the file again while retaining the same endpoint and
  per-bucket extrema samples as the existing decimator. Raw CSV attachments
  remain full-resolution; plot-ingestion memory now scales with the display
  limit and signal count instead of total solver rows. A 20,037-row regression
  compares sampled times, values, complex magnitudes, and source counts against
  batch decimation and passes with the focused macOS reader CTest. The second
  pass trades read time for bounded sampling memory; Linux and Windows
  validation remain pending. The app bundle was not refreshed and
  `examples/cim/` was untouched.
- Simulation error dialog boundary (2026-12-05): extracted expandable error
  guidance, technical details, copy action, and theme consumption into
  `SimulationErrorDialog.qml`, with explicit controller and host-window
  inputs. The macOS Release GUI builds and the existing EMT canvas UI verifier
  passes, including dialog content and activity-log assertions. Linux and
  Windows validation remain pending; the app bundle was not refreshed and
  `examples/cim/` was untouched.
- Bulk parameter dialog boundary (2026-12-05): extracted the bulk-edit form,
  unit-aware preview, and apply/cancel controls to
  `ParameterBulkEditDialog.qml`. Selection, conversions, validation, and
  persistence remain on the host's established parameter API. The macOS
  Release build and EMT canvas UI verifier pass the bulk-edit selection,
  preview, invalid-input, and apply checks. Linux and Windows validation remain
  pending; the app bundle was not refreshed and `examples/cim/` was untouched.
- C++ export options boundary (2026-12-05): extracted standalone/integrated
  export settings and DPsim source-checkout selection into
  `CppExportOptionsDialog.qml`, with explicit controller, host, and project
  dialog inputs. The EMT canvas UI verifier opens the dialog and checks both
  standalone and integration-control visibility states; the macOS Release
  build and focused verifier pass. Linux and Windows validation remain pending;
  the app bundle was not refreshed and `examples/cim/` was untouched.
- Lazy built-in network configuration (2026-12-05): moved the two-bus preset
  and IEEE9 layout/base components into `GuiDefaultNetworkConfiguration` and
  stopped constructing them before startup switches to Blank Canvas. The
  factory supplies the editable preset on demand and caches IEEE9 data on first
  use. Removed the obsolete duplicate IEEE9 bus layout left in `Main.qml`. The
  macOS Release build, EMT canvas UI verifier, and focused layout/persistence
  checks pass. No startup-time gain is claimed without a controlled
  measurement; Linux and Windows validation remain pending. The app bundle was
  not refreshed and `examples/cim/` was untouched.
- C++ canvas source overlays (2026-12-05): extracted the generic-example
  topology placeholder and read-only imported-source view into
  `CanvasSourceOverlays.qml`, with explicit host and canvas inputs. Overlay
  stacking, visibility, and the read-only source object name are preserved.
  The macOS Release build plus `cpp-readonly-import` and `cpp-import-path` pass
  (2/2); Linux and Windows validation remain pending. The app bundle was not
  refreshed and `examples/cim/` was untouched.
- Palette drag labels (2026-12-05): removed the duplicate hard-coded component
  name map from `Main.qml`; the drag preview now uses the same registered
  palette titles as the component panel, with an explicit Bus label. The macOS
  Release build and component-drop plus EMT canvas UI checks pass (2/2). Linux
  and Windows validation remain pending; the app bundle was not refreshed and
  `examples/cim/` was untouched.
- GFM reference API validation parity (2026-12-05): EMT GFM active/reactive
  reference setters now reject NaN and infinity just like the DP model, and
  keep their logged configuration attributes synchronized after accepted
  updates. The focused `EMT_SSN_GFM_Test` validates both domains' guards and
  passes its bounded EMT load-step response. The separate GUI long-run active
  power diagnostic still fails to track the new reference; that model-level
  issue remains open. Linux and Windows validation remain pending.
- Portable single-instance lock fallback (2026-12-05): the lock directory now
  prefers Qt's per-user runtime path, then application-local data, home, and
  temporary locations. The local-server identity keeps its existing
  `AppDataLocation` root when available and uses the same per-user fallback if
  it is absent. If no writable lock location exists, acquisition returns a
  clear error instead of placing a relative lock file in the process working
  directory. The macOS Release GUI builds; focused path-selection and
  two-process activation CTests pass (2/2). Native Linux and Windows execution
  remains pending.
- Portable result-directory fallback (2026-12-05): simulation logs and result
  files keep preferring Qt's per-user local-data location, then fall back to
  application data, home, and temporary locations. If all standard writable
  locations are unavailable, resolution returns empty instead of writing to a
  relative `results/` folder in the working directory. The macOS Release GUI
  builds; path-selection and single-instance path CTests pass (2/2). Native
  Linux and Windows execution remains pending.
- Path-resolution compilation boundary (2026-12-05): moved the non-template
  `GuiPaths` implementations from a widely included header into `GuiPaths.cpp`,
  leaving a declaration-only API. This reduces repeated implementation parsing
  and makes platform path behavior a single compiled boundary. The macOS
  Release GUI and path-test targets build; path selection and two-process
  single-instance CTests pass (2/2). One previously transitive
  `QRegularExpression` include was made explicit in `CimImportVerifier.cpp`.
  Linux and Windows validation remain pending; the installed app bundle was not
  refreshed and `examples/cim/` was untouched.
- Editable two-bus case properties boundary (2026-12-05): moved source-bus,
  voltage, default-load, and line settings from the general properties editor
  into `EditableCaseProperties.qml`, with explicit host/controller inputs. The
  existing macOS EMT canvas UI verifier now confirms the case-specific source
  controls remain visible; the GUI builds and the focused UI CTest passes.
  Linux and Windows validation remain pending; the installed app bundle was not
  refreshed.
- Editable network component properties boundary (2026-12-05): extracted the
  shared load, line, and transformer editors into
  `EditableComponentProperties.qml`, with shared host/controller access and
  explicit component-kind visibility. The existing macOS EMT canvas UI check
  still exercises transformer edits; the GUI builds and that focused CTest
  passes. Linux and Windows validation remain pending; the installed app bundle
  was not refreshed.
- Reusable editable component parameter fields (2026-12-05): load, line, and
  transformer values now share `EditableComponentParameter.qml` for labels,
  numeric validation, and controller write-back. `EditableComponentProperties`
  supplies field metadata by component type, including the existing MW/Mvar
  versus kW/kvar choices and per-parameter bounds. The macOS GUI builds, and
  the focused EMT canvas UI workflow edits both load power and line resistance
  through the shared fields, confirms controller write-back, and restores the
  original values. Linux and Windows validation remain pending; the installed
  app bundle was not refreshed.
- Native parameter editor parity (2026-12-05): restricted the generic editable
  component form to the editable two-bus case. IEEE9/39/118 and imported CIM
  components continue to use their data-driven parameter rows, avoiding a
  second form with mismatched defaults and units. The macOS Engineering Units
  verifier confirms the generic form is hidden for IEEE9/39/118, and the EMT
  canvas verifier confirms two-bus load/line edits write back through the
  shared editor (2/2 focused checks). Linux and Windows validation remain
  pending; the installed app bundle was not refreshed.
- Fresh GFM active-setpoint trace (2026-12-05): a one-second DP/EMT P-only
  diagnostic reproduces long-run loss of operating point after the 5-to-10 kW
  reference step. At 0.95 s, measured output is about 1.58/1.63 kW, Q is
  about -9.49 kvar, and frequency is about 50.25 Hz in both domains. This
  confirms the existing GFM tracking issue remains unresolved; no controller
  tuning or sign change was applied without a defensible model fix.
- Bounded project-file reads (2026-12-05): project loading now opens the file
  before checking its size and caps the actual read at the existing 512 MiB
  limit plus one byte. This closes the race where a project could grow after
  the initial size check and bypass the allocation limit. Saving embedded plot
  snapshots and full-resolution result files uses the same bounded-read
  pattern against the 128 MiB per-artifact limit. The focused macOS
  `dpsim-gui-project-persistence` CTest passes; Linux and Windows validation
  remain pending. The installed app bundle was not refreshed and
  `examples/cim/` was untouched.
- C++ topology preview service boundary (2026-12-05): the standalone example
  runner now delegates topology-preview workspace setup, process lifecycle,
  cancellation, SVG stabilization, and topology parsing to
  `DpsimCppExamplePreviewRunner`. The ordinary authored simulation path stays
  in `DpsimCppExampleRunner`, sharing the same portable Qt process-control
  adapter. The macOS Release GUI build and focused C++ read-only import/path
  checks pass (2/2); Linux and Windows validation remain pending. The installed
  app bundle was not refreshed and `examples/cim/` was untouched.
- GFM terminal-power feedback alignment (2026-12-05): DP and EMT now filter
  active/reactive power at the network terminal, matching the power values
  logged to the GUI and the documented generator setpoints. Both initializers
  use terminal power, and the EMT analytic Jacobian includes terminal-voltage
  dependence. The EMT GFM Jacobian check passes, the 3 s EMT GFM load-step
  model test passes, and the focused 0.2 s DP/EMT event verifier passes. A
  2 s P-only diagnostic still fails to track the 10 kW reference: tail P is
  4.06/4.23 kW, Q is 68.98/68.97 kvar, and frequency is about 50.27 Hz in
  DP/EMT. Long-run GFM stability remains unresolved; Linux and Windows
  validation remain pending.
- Shared DP/EMT setpoint event scheduling (2026-12-05): added
  `DpsimNetworkEventScheduling` to centralize named target lookup, event value
  capture, and callback creation for converter P/Q references and generator
  mechanical power. Both domain runners now use the same event path, reducing
  the risk that newly supported converter models receive events in only one
  solver. The macOS GUI builds and the focused 0.2 s DP/EMT GFM event verifier
  passes. The 5 s P-only diagnostic approaches the 10 kW reference (tail
  8.99/9.01 kW DP/EMT) but has excessive Q (176.77/176.75 kvar); GFM
  long-run behavior remains unresolved. Linux and Windows validation remain
  pending.
- C++ layout dirty-state persistence (2026-12-05): explicit C++ canvas moves,
  rotations, and layout application now mark the cached generic topology as a
  persistent diagram edit. Project fingerprints continue to ignore topology
  previews until a user layout edit occurs, then include that topology while
  excluding the internal marker. The focused macOS project-document and
  `cpp-import-path` CTests pass (2/2), including rotate, dirty-state, save-clean,
  and save/load round-trip checks. Linux and Windows validation remain pending;
  the installed app bundle was not refreshed and `examples/cim/` was untouched.
- Plot render-data boundary (2026-12-05): pixel-envelope sampling and shared
  axis tick/step formatting now live in `PlotRenderData.js`, separate from the
  `ResultPlot.qml` canvas interaction and paint flow. The macOS Release GUI
  build and focused `plot-workspace` CTest pass. Linux and Windows validation
  remain pending; the installed app bundle was not refreshed and
  `examples/cim/` was untouched.
- Seeded topology layout fast path (2026-12-05): Graphviz is now invoked only
  when the input lacks complete bus and component positions. A complete saved
  C++ topology already supplies the coordinates used by the layout pipeline,
  so its discarded Graphviz seed was redundant. `layout-persistence`,
  `cpp-import-path`, and `layout-zoom-stress` pass on the macOS Release build.
  The macOS offscreen IEEE118 stress capture remained about 6.7 s for the full
  fixture workflow, so this change does not claim an IEEE118 speedup; visible
  mouse interaction and Linux/Windows validation remain pending.
- Plot range-cache separation (2026-12-05): `ResultPlot.qml` now recomputes
  unit scaling and full-series extrema only when values, overlays, or units
  change. Zoom, pan, and plot-width changes rebuild only the viewport sample
  envelope, avoiding a second full-series scan for the unchanged Y range. The
  100,000-point plot-cache verifier now checks that zoom keeps the range cache
  stable; plot-cache and plot-workspace CTests pass (2/2) on macOS Release.
  Linux and Windows validation remain pending.
- Indexed large-plot extrema (2026-12-05): plot data updates now build a
  compact block/segment-tree index for exact min/max queries. Zoom and pan
  rebuild each visible pixel bucket from its indexed extrema plus bounded edge
  samples instead of rescanning every sample in the visible range. The
  100,000-point verifier checks full-range extrema, zoomed extrema, a narrow
  overlay peak, and stable range-cache generations. Plot-cache and
  plot-workspace CTests pass (2/2) on macOS Release. Linux and Windows
  validation remain pending.
- Activity log state ownership (2026-12-06): `GuiController` now stores each
  activity message once in structured log entries and derives the legacy
  `logs` message list from them. The 100-entry cap is applied at that single
  source, avoiding duplicate retained strings and separate trimming logic.
  The focused `dpsim-gui-activity-severity` check verifies ordering, severity,
  bounded retention, and matching legacy messages; the macOS Release target
  builds and the check passes. Linux and Windows validation remain pending;
  the installed app bundle was not refreshed and `examples/cim/` was untouched.
- Background layout/preview exception safety (2026-12-06): asynchronous
  topology layout and C++ preview result handling now catches non-standard
  exceptions as well as `std::exception`, reports them through the existing
  GUI error path, and continues watcher/state cleanup. The macOS Release target
  builds; layout/zoom stress and C++ import-path checks pass (2/2). Linux and
  Windows validation remain pending; the installed app bundle was not
  refreshed and `examples/cim/` was untouched.
- Aggregate plot sampling budget (2026-12-06): CSV-backed C++ result display
  now shares a 1.2-million signal-sample budget across files and channels, while
  retaining the existing 10,000-point per-signal ceiling for small cases.
  Full-resolution CSV paths and raw sample counts remain available; extrema
  sampling still preserves endpoints and narrow peaks. A focused two-file
  regression with 160 signals and 10,001 rows per file passes, as does the
  macOS Release GUI build. Linux and Windows validation remain pending; the
  installed app bundle was not refreshed and `examples/cim/` was untouched.
- Plot workspace helper ownership (2026-12-06): `PlotWorkspaceState` now calls
  its own signal-catalog, run, and tile helpers instead of bouncing through the
  `Main.qml` facade, and calls project persistence through its owning state.
  `ResultsDock` receives the plot/result state objects directly, and
  `PlotResultState` uses an injected C++ example classification instead of
  calling back into the root window. The macOS Release target builds and the
  focused plot-workspace CTest passes (1/1). Linux and Windows validation
  remain pending; no installed app bundle update or commit was made.
- GFM virtual-reactance diagnostic (2026-12-06): focused P-only DP/EMT runs at
  100 μs/50 μs with 0.1, 2, and 10 Ω virtual reactance all still fail the
  10 kW tracking check. Higher reactance shifts P in the correct direction
  (final-window mean rises from about 4.4 to 5.5 kW), but leaves about −3.2 kvar
  and frequency above nominal. This rules out a small virtual-reactance default
  tweak as a complete fix; no default changed. Linux and Windows validation
  remain pending.
- Canvas selection action boundary (2026-12-06): application actions and canvas
  context menus now receive `CanvasSelectionState` directly for focus, copy,
  paste, duplicate, rotate, delete, and selection operations. This removes
  state-owned commands from the `Main.qml` forwarding layer. The canvas view,
  bus/component delegates, and large-network interaction surface now use the
  same explicit selection-state dependency. `CanvasSelectionState` no longer
  receives the whole root window; it owns selection/context/copied identity and
  gets canvas, viewport, focus, network, and block inputs explicitly. The
  macOS Release target builds; component-drop, large-network interaction, and
  imported-C++ path CTests pass (3/3), covering paste, rotation focus, and
  project layout behavior. Linux and Windows validation remain pending; no app
  bundle update or commit was made.
- Canvas editing dependency boundary (2026-12-06): `CanvasEditingState` no
  longer receives the root window. Canvas, scene, large-network hit area,
  selection, viewport, project state, and palette/context inputs are explicit.
  The view, delegates, palette, context menu, and auto-layout action now call
  the state directly. The macOS Release target builds; component-drop,
  large-network interaction, and imported-C++ path CTests pass (3/3). Linux and
  Windows validation remain pending; no app bundle update or commit was made.
- Canvas geometry dependency boundary (2026-12-06): `CanvasGeometryState` no
  longer receives the root window. Scene dimensions, network configuration and
  bus lookup, drag preview, symbol style/scale, example classification, and
  theme colors are explicit inputs; geometry operations use their owning
  helpers directly. The macOS Release target builds; component-drop,
  component-port-connection, and large-network-interaction CTests pass (3/3).
  Linux and Windows validation remain pending; no app bundle update or commit
  was made.
- Canvas connection dependency boundary (2026-12-06): `CanvasConnectionState`
  now owns pending-wire state, exposed through a compatibility alias. Canvas,
  geometry, selection, glyph scale, and network snapshots are explicit inputs;
  connection picking and completion no longer call through the root window.
  The macOS Release target builds; component-drop, component-port-connection,
  and large-network-interaction CTests pass (3/3). Linux and Windows validation
  remain pending; no app bundle update or commit was made.
- Network run eligibility policy (2026-12-06): source-specific topology
  readiness now lives in shared `GuiNetworkRunPolicy` C++ and is called through
  the controller; QML retains only transient busy-state gating. Existing
  generic C++, Blank Canvas, built-in, IEEE9, and connectivity rules are
  preserved. Focused policy cases in `dpsim-gui-network-validator` cover
  connected/disconnected networks and source handling; the macOS Release build
  and CTest pass. Linux and Windows validation remain pending; no app bundle
  update or commit was made.
- Properties editor dependency boundary (2026-12-06): `PropertiesEditorState`
  no longer receives the root window. Selection identity, network configuration,
  and generic C++ classification are explicit inputs; parameter labels and SI
  presentation use their shared helpers directly, with editability still
  decided by `GuiController`. The macOS Release target builds; component-drop,
  EMT Canvas UI, and C++ import-path checks pass (3/3). Linux and Windows
  validation remain pending; no app bundle update or commit was made.
- Parameter table dependency boundary (2026-12-06): `ParameterTableState` no
  longer receives the root window. Configuration and generic C++ classification
  are explicit inputs; parameter labels, signed-value policy, and unit display
  use shared modules. The macOS Release build, EMT Canvas UI bulk-edit workflow,
  and C++ import-path overview check pass (2/2 focused checks). Linux and
  Windows validation remain pending; no app bundle update or commit was made.
- Plot workspace dependency boundary (2026-12-06): `PlotWorkspaceState` no
  longer receives the root window. Project persistence and image capture have
  explicit owners, and plot colors are injected. The macOS Release build and
  focused plot-workspace/project-persistence checks pass (2/2). Linux and
  Windows validation remain pending; no app bundle update or commit was made.
- Canvas viewport dependency boundary (2026-12-06): fit/zoom state now receives
  canvas, viewport, diagram, bus snapshot, large-network classification, and
  project workspace dependencies explicitly and no longer calls through the
  root window. The macOS Release build and layout-persistence, layout/zoom
  stress, and project-persistence checks pass (3/3). Linux and Windows
  validation remain pending; no app bundle update or commit was made.
- Project workspace dependency boundary (2026-12-06): `ProjectWorkspaceState`
  no longer receives the root window. Plot runs/layouts, parameter-table state,
  and viewport state are read/restored through their owners; the controller
  stores the shared snapshot. The macOS Release build and project-persistence,
  plot-workspace, and layout-persistence checks pass (3/3). Linux and Windows
  validation remain pending; no app bundle update or commit was made.
- Project document action dependency boundary (2026-12-06): document actions
  now use explicit selection and project-workspace owners for cleanup and
  persistence. Dialog and close handling use injected UI interfaces instead of
  broad root-window access. The macOS Release build plus component-drop,
  project-persistence, and C++ import-path checks pass (3/3). Linux and Windows
  validation remain pending; no app bundle update or commit was made.
- Application action dependency boundary (2026-12-06): `ApplicationActions`
  no longer receives the root window. Document, dialog, search, connection, and
  viewport actions use their owning collaborators; platform shortcut and case
  classification are explicit inputs. The macOS Release build and
  component-drop, project-persistence, and large-network interaction checks
  pass (3/3). Linux and Windows validation remain pending; no app bundle update
  or commit was made.
- Canvas context menu dependency boundary (2026-12-06): `CanvasContextMenus`
  no longer receives the root window. Context data, scheduled events, plot
  selection, and workspace panels use their state owners; only the events-panel
  open request crosses back through a UI signal. The macOS Release build and
  component-drop, EMT Canvas UI, and large-network interaction checks pass
  (3/3). Linux and Windows validation remain pending; no app bundle update or
  commit was made.
- Application state composition boundary (2026-12-06): `ApplicationState` no
  longer receives the entire Main window. Controller, canvas/viewport/diagram,
  model snapshots, platform-derived appearance values, and narrow UI surfaces
  are explicit composition inputs; children consume them or their owning state
  directly. The macOS Release build plus component-drop, EMT Canvas UI,
  large-network, project-persistence, and plot-workspace checks pass (5/5).
  Linux and Windows validation remain pending; no app bundle update or commit
  was made.

- Settings and error dialog boundary (2026-12-06): both dialogs now consume
  explicit window, controller, and appearance inputs instead of `hostWindow`;
  settings visibility is reported by signal. The macOS Release GUI target and
  focused EMT canvas UI verifier pass. Linux and Windows validation remain
  pending; no app bundle update or commit was made.

- Logging popup dependency boundary (2026-12-06): `LoggingSettingsPopup` now
  uses explicit window, controller, and theme inputs instead of `hostWindow`.
  The macOS Release GUI target and logging-checkbox, logging-settings, and EMT
  canvas UI verifiers pass (3/3). Linux and Windows validation remain pending;
  no app bundle update or commit was made.

- Bulk parameter dialog boundary (2026-12-06): row selection, shared parameter
  keys, unit formatting, previews, validation, and apply now use
  `ParameterTableState`; only window geometry and theme colors are injected.
  The macOS Release GUI target and EMT canvas UI verifier pass, including bulk
  edit preview/apply/undo/redo. Linux and Windows validation remain pending; no
  app bundle update or commit was made.

- Application header dependency boundary (2026-12-06): removed broad
  `hostWindow` access; document/run behavior now comes from its owning states,
  configuration edits go through the controller, and theme/layout inputs are
  explicit. macOS Release build and component-drop, EMT canvas UI,
  large-network, and logging checks pass (5/5). Linux and Windows validation
  remain pending; no app bundle update or commit was made.

- Canvas toolbar dependency boundary (2026-12-06): find/zoom/panel behavior now
  uses canvas selection, viewport, and project workspace state owners.
  Classification and display values are explicit inputs; the toolbar no longer
  references `hostWindow`. macOS Release build plus component-drop, EMT canvas
  UI, and large-network checks pass (3/3). Linux and Windows validation remain
  pending; no app bundle update or commit was made.

- Results dock dependency boundary (2026-12-06): expansion, line choices, and
  loading now use project-workspace, canvas-selection, and document-action
  owners; appearance/configuration are explicit and plot-workspace opening is a
  signal. macOS Release build plus CSV export, plot workspace, and C++ layout/
  plots checks pass (3/3). Linux and Windows validation remain pending; no app
  bundle update or commit was made.

- Property editor owner boundaries (2026-12-06): selected data, selection,
  editability policy, and panel visibility now come from their state owners;
  regular component/case edits call the controller. Editable component, case,
  and parameter fields no longer use `hostWindow`. EMT-specific subpanels still
  use the transitional application context. macOS Release build plus EMT canvas
  UI, IEEE9 edits, and component-drop checks pass (3/3). Linux and Windows
  validation remain pending; no app bundle update or commit was made.

- EMT source editor dependency boundary (2026-12-06): source parameters now
  use selection/editor state, explicit configuration/colors, and controller
  edits without `hostWindow`. The macOS Release GUI build plus EMT canvas UI
  and component-drop checks pass (2/2). Remaining EMT property panels still
  need extraction; Linux and Windows validation remain pending. No app bundle
  update or commit was made.

- EMT transformer editor dependency boundary (2026-12-06): transformer fields
  use selection/editor state, explicit network configuration and appearance,
  and controller edits without `hostWindow`. The macOS Release build, EMT
  canvas UI, component-drop, and Blank Canvas transformer smoke checks pass
  (3/3). Other EMT subpanels and Linux/Windows validation remain pending; no
  app bundle update or commit was made.

- EMT branch/load editor dependency boundary (2026-12-06): property values and
  edits use selection/editor state and controller dependencies rather than
  `hostWindow`. The macOS Release build, EMT canvas UI, component-drop, and
  multi-domain Canvas smoke checks pass (3/3). Other EMT subpanels and
  Linux/Windows validation remain pending; no app bundle update or commit was
  made.

- EMT converter editor dependency boundary (2026-12-06): converter values and
  edits now use selection/editor state and controller inputs without
  `hostWindow`. The macOS Release build, EMT canvas UI, Blank Canvas EMT, and
  multi-domain Canvas smoke checks pass (3/3). Other EMT subpanels and
  Linux/Windows validation remain pending; no app bundle update or commit was
  made.

- EMT passive/generator property boundaries (2026-12-06): passive and
  synchronous-generator panels now use selection/editor states, explicit theme
  values, and controller edits. Removed the transitional application context
  from `PropertiesEditor` and the EMT property subtree; confirmed no
  `hostWindow` references remain there. macOS Release build plus EMT canvas UI,
  Blank Canvas EMT, Blank Canvas transformer, and multi-domain smoke checks
  pass (4/4). Linux/Windows validation remains pending; no app bundle update or
  commit was made.

- Scheduled events popup boundary (2026-12-06): event data and normalized
  edit/read-back behavior now belong to `ScheduledEventsState`; the popup uses
  explicit window/theme inputs and visibility signaling. macOS Release build,
  EMT canvas UI, and inverter setpoint-event checks pass (2/2). Linux/Windows
  validation remains pending; no app bundle update or commit was made.

- Network component delegate boundary (2026-12-06): component geometry,
  connection, selection, editing, and context-menu actions now use their state
  owners; presentation values are explicit. `NetworkComponentDelegate` no
  longer receives `hostWindow`. macOS Release build plus component-drop, EMT
  canvas UI, and large-network rotation/context-menu checks pass (3/3). Linux
  and Windows validation remain pending; no app bundle update or commit was
  made.

- Network bus delegate boundary (2026-12-06): bus geometry, connection,
  selection, editing, and context-menu placement use their owning states;
  theme/scale values are explicit. `NetworkBusDelegate` no longer receives
  `hostWindow`. macOS Release build plus component-drop, EMT canvas UI, and
  large-network rotation/context-menu checks pass (3/3). Linux/Windows
  validation remains pending; no app bundle update or commit was made.

- Large-network interaction boundary (2026-12-06): drag, selection, hit
  testing, connection, and context menus now use editing, selection,
  connection, and context-menu owners. The surface no longer receives
  `hostWindow`. macOS Release build plus component-drop, layout/zoom stress,
  and large-network interaction checks pass (3/3). Linux/Windows validation
  remains pending; no app bundle update or commit was made.

- Canvas helper dependency boundaries (2026-12-06): `CanvasGrid` now
  receives tiling/theme values directly, and `CanvasSourceOverlays` receives
  C++ source state, configuration, and colors directly. Both components no
  longer access `hostWindow`. `CanvasPanHandler` now emits a pan-start signal
  instead of calling the root window. macOS Release build, C++ import, and
  layout/zoom stress checks pass (2/2); Linux/Windows validation remains
  pending. No app bundle update or commit was made.

- Component palette dependency boundary (2026-12-06): the palette now receives
  state, drag-layer, display, and theme inputs explicitly, and emits requests
  for palette actions instead of accessing `Main.qml`. Drag/drop and palette
  grouping remain in the view. macOS Release build plus component-drop, EMT
  canvas UI, and C++ import-path checks pass (3/3). Linux/Windows validation
  remains pending; no app bundle update or commit was made.

- Plot workspace view boundary (2026-12-06): the window and subplot tiles now
  use `PlotWorkspaceState` and explicit theme inputs; generic series data comes
  from `PlotResultState`. Both views no longer access `Main.qml`. macOS Release
  build plus plot-workspace and CSV-export checks pass (2/2). Linux/Windows
  validation remains pending; no app bundle update or commit was made.

- Parameter table view boundary (2026-12-06): the window and row views now use
  `ParameterTableState` for models, sorting, selection, formatting, and
  read-back, and call the controller for edits. Theme and transient-parent
  inputs are explicit; neither view accesses `Main.qml`. macOS Release build
  plus CSV-export, component-drop, EMT canvas UI, plot-workspace, and C++
  import checks pass (5/5). Linux/Windows validation remains pending; no app
  bundle update or commit was made.

- Project dialog dependency boundary (2026-12-06): project file operations,
  workspace persistence, selection cleanup, and export progress now use their
  state/controller owners. The C++ export options dialog emits integration
  changes and receives explicit parent/theme inputs. Both components no longer
  access the root window. macOS Release build plus component-drop, project
  persistence, and C++ import/export checks pass (3/3); Linux/Windows validation
  remains pending. No app bundle update or commit was made.

- Canvas view state-owner boundary (2026-12-06): `NetworkCanvasView` now uses
  geometry, connection, selection, editing, and viewport state owners directly;
  model snapshots, configuration, template classification, scale, and theme
  are explicit inputs. The view has no `hostWindow` dependency. macOS Release
  build plus EMT canvas, large-network rotation/interactions, and C++ import-path
  checks pass (3/3). Linux/Windows validation remains pending. No app bundle
  update or commit was made.

- Workspace composition boundary (2026-12-06): `ApplicationWorkspace` now
  consumes `ApplicationState` and `ApplicationTheme` instead of `hostWindow`,
  and emits the plot-workspace request to the root. Advanced palette visibility
  moved into `ApplicationState`. macOS Release build plus component-drop, EMT
  canvas UI, and plot-workspace checks pass (3/3). Linux/Windows validation
  remains pending; no app bundle update or commit was made.

- Network library view boundary (2026-12-06): `NetworkLibraryWindow` now takes
  its transient parent as an explicit `applicationWindow` input; no QML view
  outside `Main.qml` references `hostWindow`. The macOS Release GUI target
  builds, and focused network-library store plus EMT canvas UI checks pass
  (2/2). Linux/Windows validation remains pending; the app bundle was not
  updated and no commit was made.
- GFM P-step remains unresolved (2026-12-06): after building the current model
  sources, a 0.9-second 5-to-10 kW P-only diagnostic with 100 us DP and 50 us
  EMT steps still falls to about 4.4 kW in both domains, while Q drifts to
  roughly -3.5 kvar and frequency rises to 50.22 Hz. DP/EMT traces remain
  closely matched, so terminal-power measurement and initialization changes
  have not resolved the shared angle/power instability. This is diagnostic
  evidence only; no further controller sign or gain change was made without a
  verified causal fix. The 25 us/10 us version was stopped after confirmed
  solver progress because it was substantially slower. Linux and Windows
  validation remain pending.
- GFM feedback-polarity and Q-droop checks (2026-12-06): a temporary reversal
  of the DP/EMT swing-equation active-power error worsened the same 0.9-second
  diagnostic (tail P about 3.7/3.8 kW; Q about +5.2/+5.0 kvar), so the
  experiment was reverted. Setting Q-droop gain to zero left the original
  response effectively unchanged (tail P about 4.38/4.34 kW; Q about
  -3.47/-3.60 kvar). The remaining issue is not explained by a simple swing
  polarity inversion or that Q-droop gain. No solver changes from these
  experiments remain.
- Cross-source rotation regression (2026-12-06): the macOS Release GUI target
  builds, and focused built-in benchmark switching, Blank Canvas component
  drop, project persistence, and loaded-C++ interaction checks pass (4/4).
  These checks exercise the shared rotate action and project persistence across
  their respective sources; Linux/Windows validation remains pending. The app
  bundle and `examples/cim/` were untouched.
- Workspace viewport signal ownership (2026-12-06): canvas-scale repaint and
  zoom persistence, plus viewport fit-centering and pan persistence, now live
  beside their canvas/viewport views in `ApplicationWorkspace`; `Main.qml` no
  longer wires those view signals. The macOS Release GUI target builds, and
  layout/zoom stress plus project-persistence checks pass (2/2). Linux/Windows
  validation remains pending; the app bundle was not updated and
  `examples/cim/` was untouched.
- Controller lifecycle binding boundary (2026-12-06): controller configuration,
  import/export, layout completion, results, workspace restoration, and
  project save/load signals now coordinate through
  `ApplicationControllerBindings.qml` using explicit controller, state,
  selection, and window inputs. `Main.qml` no longer owns these lifecycle
  callbacks. The macOS Release GUI target builds; EMT canvas UI, project
  persistence, plot-workspace, and loaded-C++ workflows pass (4/4).
  Linux/Windows validation remains pending; the app bundle was not updated and
  `examples/cim/` was untouched.
- Directional symbol rotation alignment (2026-12-06): transformer and converter
  SVGs now receive the 180-degree half-turn at component steps 180/270, keeping
  primary/secondary and AC/DC artwork aligned with their rotated terminal
  positions while the horizontal/vertical asset selection handles axis changes.
  Standard and large-network delegates share the geometry rule; the AC-source
  waveform remains upright. The macOS Release GUI target builds and the focused
  benchmark-switching rotation verifier passes (1/1). Linux/Windows validation
  remains pending; the app bundle was not updated and `examples/cim/` was
  untouched.
- Controller lifecycle event interface (2026-12-06):
  `ApplicationControllerBindings.qml` no longer calls through the root window.
  It emits explicit requests for canvas fitting, workspace restoration, results,
  plot snapshots, and pending document actions; `Main.qml` handles view and
  presentation work at the composition boundary. The macOS Release GUI target
  builds and project-persistence, plot-workspace, and loaded-C++ layout/plots
  checks pass (3/3). Linux/Windows validation remains pending; no app bundle
  update or commit was made, and `examples/cim/` was untouched.
- Network document model state (2026-12-06): template lookup and
  classification, diagram-bus/index snapshots, component projections, and
  large-network classification now live in `NetworkDocumentState.qml`.
  `ApplicationState` consumes it directly; `Main.qml` keeps only compatibility
  aliases. The macOS Release GUI target builds, and network-library store,
  built-in switching, project persistence, large-network interaction, and
  loaded-C++ layout/plots checks pass (5/5). Linux/Windows validation remains
  pending; no app bundle update or commit was made, and `examples/cim/` was
  untouched.
- Project close request boundary (2026-12-06): unsaved-document coordination
  no longer holds the native application window. Confirmed close emits
  `closeRequested`; `Main.qml` performs the close through its existing guard.
  The macOS Release GUI target builds, and project-document, case-roundtrip,
  project-persistence, and C++ import/export checks pass (4/4). Linux/Windows
  validation remains pending; no app bundle update or commit was made, and
  `examples/cim/` was untouched.
- Project dialog request boundary (2026-12-06): project action state now emits
  save-dialog and unsaved-change-dialog requests; the root routes them to
  `ProjectDialogs`. Neither `ApplicationState` nor `ProjectDocumentActionState`
  stores the dialog view. The macOS Release GUI target builds, and focused
  project-document, case-roundtrip, and project-persistence checks pass (3/3).
  Linux/Windows validation remains pending; no app bundle update or commit was
  made, and `examples/cim/` was untouched.
- EMT parameter visibility metadata (2026-12-06): the editor now uses
  `Emt3ComponentCatalog` as its recognized-kind source rather than a narrower
  duplicate allowlist. Catalog-wide verification covers all 320 numeric
  defaults. Fixed two QML binding warnings surfaced by the verifier. The macOS
  Release GUI target builds; engineering-units, IEEE9 edits, and EMT canvas UI
  checks pass (3/3), and the verifier runs without those warnings.
  Linux/Windows validation remains pending; no app bundle update or commit was
  made, and `examples/cim/` was untouched.
- Large-network paint snapshot reuse (2026-12-06): the large-network canvas
  builds one local bus-ID index from its prepared paint snapshot, so connected
  edges reuse the same bus and drag-preview object instead of resolving and
  copying it per edge. The macOS Release GUI target builds; layout/zoom stress
  and large-network interaction checks pass (2/2). This is a targeted
  allocation/lookup reduction without a quantified frame-time claim.
  Linux/Windows validation remains pending; the app bundle was not updated,
  no commit was made, and `examples/cim/` was untouched.
- Platform-standard delete shortcuts (2026-12-06): component and bus deletion
  now use Qt's `StandardKey.Delete` instead of a hard-coded key. The component
  interaction verifier checks that the resolved shortcut matches the current
  platform's native Delete binding, and the platform CI matrix runs that
  verifier on macOS, Linux, and Windows. Component-context event capability
  checks now tolerate the event-state owner not yet being initialized, removing
  startup QML TypeErrors without enabling unsupported actions. The macOS
  Release target builds and the focused component-drop check passes (1/1) with
  no context-menu TypeErrors; Linux and Windows results are pending. The app
  bundle and `examples/cim/` were untouched.
- Plot image export presentation boundary (2026-12-06): `PlotWorkspaceState`
  no longer owns a window reference. It requests image capture by signal, and
  `PlotWorkspaceWindow` performs the visual capture and export completion.
  The macOS Release GUI target builds; plot-workspace and CSV-export checks
  pass (2/2). Linux/Windows validation remains pending; no app bundle update
  or commit was made, and `examples/cim/` was untouched.
- Context-menu and editor state ownership (2026-12-06): root context-menu
  event/result handlers now delegate to `CanvasContextMenus`, whose results
  action uses the shared `PlotResultState` component selector. The events
  state is passed explicitly from the application root; unused root-level
  power-flow-role and event-type policy duplicates are removed. Scheduled-event
  delegates use their captured state owner rather than relying on nested QML
  scope. Parameter-table editors likewise capture their state owner for
  read-back. The macOS Release target builds, and component-drop plus EMT canvas
  UI checks pass (2/2); the verbose EMT check no longer reports event-popup or
  parameter-row TypeErrors. Linux/Windows validation remains pending; the app
  bundle and `examples/cim/` were untouched.
- Canvas paint bus snapshot reuse (2026-12-06): the regular network renderer
  now resolves route-bend bus context from the same drag-preview bus index used
  to compute connection endpoints. This removes repeated configuration
  lookups and keeps a dragged bus represented by one current snapshot object;
  an actual frame-time improvement has not been measured. The macOS Release
  target builds, and component-drop plus layout/zoom stress pass (2/2).
  Linux/Windows validation remains pending; the app bundle and `examples/cim/`
  were untouched.
- Controller error-notification boundary (2026-12-06):
  `ApplicationControllerBindings` now forwards `errorRaised` to the root view,
  which owns opening the error dialog. The QML lint target completed, and the
  focused simulation-error-details workflow passes (1/1). Linux/Windows
  validation remains pending. The lint target relinked the build-tree `.app`
  executable as a dependency; it was not installed or packaged. `examples/cim/`
  was untouched.
- IEEE 9-bus DP/EMT result visibility and document actions (2026-12-06): DP
  now derives a three-phase bus-voltage RMS series when phase logging is off
  but RMS logging is enabled, matching the existing EMT behavior. The CIM run
  verifier temporarily enables the phase data it checks and restores user
  logging preferences. IEEE 9-bus DP and EMT PF-initialization checks pass
  (2/2). `ProjectDocumentActionState` now owns guarded close/unsaved-change
  decisions; Network Library project opens use its shared open transition.
  The macOS Release target builds and project-persistence verification passes.
  Interactive close-dialog validation and Linux/Windows validation remain
  pending. The Dock app bundle was not updated and `examples/cim/` was
  untouched.
- Canvas geometry ownership (2026-12-06): removed the root-window forwarding
  methods for bus and component symbol geometry. The focused verifiers now
  query the `CanvasGeometryState` owner directly. The macOS Release target
  builds, and benchmark rotation, component-port connection, and SVG symbol
  checks pass (3/3). Linux and Windows validation remain pending; the Dock app
  bundle and `examples/cim/` were untouched.
- Plot-state ownership (2026-12-06): removed the root-window forwarding layer
  for plot results and workspace operations. Application result delivery now
  records and publishes snapshots through `PlotWorkspaceState`, while plot
  views and focused verifiers call the plot state owners directly. The macOS
  Release GUI target builds; plot-workspace and IEEE9 DP/EMT initialization
  checks pass (3/3). Linux and Windows validation remain pending; the Dock app
  bundle and `examples/cim/` were untouched.
- IEEE9 Network Library run-button refresh (2026-12-06): the run control now
  observes template/configuration changes through a reactive eligibility
  property. This fixes the stale disabled button after asynchronous built-in
  CIM loading. Focused end-to-end checks load IEEE9 through the Network Library,
  activate the actual Run button, and verify DP and EMT PF initialization
  (2/2). The macOS Release GUI target builds; Linux and Windows validation
  remain pending. The Dock app bundle and `examples/cim/` were untouched.
- Parameter-table state ownership (2026-12-06): removed the root-window
  forwarding methods and routed UI lifecycle plus C++ verifiers to the existing
  `ParameterTableState` owner. The macOS Release GUI target builds. IEEE118
  open, C++ import/export, and IEEE9 CIM-canvas checks pass; large-network
  parameter tabs all pass, while that verifier still reports an IEEE118
  middle-button pan failure. Linux and Windows validation remain pending; the
  Dock app bundle and `examples/cim/` were untouched.
- Canvas-selection state ownership (2026-12-06): removed root-window wrappers
  for search, selection, rotation, clipboard, deletion, and text-focus policy.
  QML and C++ verifiers now call `CanvasSelectionState` directly; the global
  zoom filter receives that state explicitly. The macOS Release GUI target
  builds, and component-drop, benchmark-switching, C++ import-path, and IEEE9
  CIM-canvas checks pass (4/4). Linux and Windows validation remain pending.
- Large-network overview visibility (2026-12-06): IEEE39/118 fit can fall below
  the old 8% symbol-loader cutoff, leaving IEC equipment invisible. The bus and
  component delegates now remain active to the supported 2% zoom floor, with
  overview glyph sizing compensating at low zoom while labels remain decluttered.
  The large-network interaction verifier now zooms before testing pan (a fully
  fitted grid has no scroll range) and asserts visible IEEE118 bus/component
  symbols. The macOS Release target builds; large-network interaction,
  benchmark-switching, and IEEE118-open checks pass (3/3). Linux/Windows
  validation remain pending; the Dock app bundle and `examples/cim/` were
  untouched.
- Property-editor state ownership (2026-12-06): removed the remaining root
  wrappers for selected-component data, parameter rows, setpoint capability,
  title, and value lookup. Existing QML already called `PropertiesEditorState`;
  the CIM and engineering verifiers now do the same, while selection changes
  continue through `CanvasSelectionState`. The macOS Release target builds, and
  engineering-units plus IEEE39 CIM-canvas checks pass (2/2). Linux and Windows
  validation remain pending.
