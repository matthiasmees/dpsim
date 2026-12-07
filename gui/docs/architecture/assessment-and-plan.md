# DPsim GUI architecture audit and staged plan

## Measure large-network grid paint cost (2026-12-06)

The layout/zoom stress verifier now reads grid paint duration and dot count
separately from network Canvas timing. One macOS offscreen run measured 0 ms
for IEEE9 (3,476 dots) and 1 ms for IEEE39/IEEE118 (1,638 dots); the workflow
passed. This single run is not controlled and does not justify batching. The
IEEE118 heartbeat gap remained 105 ms, indicating the canvas grid is not the
measured interaction bottleneck; visible desktop and Linux profiling remain
open.

## Remove the second-looking canvas lattice (2026-12-06)

The large-network canvas uses a single `CanvasGrid`, but its dashed horizontal
and vertical strokes produced a second-looking square lattice at low zoom.
Changed the grid painter to draw one zoom-aware pattern of pixel-sized dots.
The macOS IEEE9/39/118 layout/zoom stress workflow passes (1/1), including
repeated layout, zoom, and pan; Linux and Windows validation remain pending.
A desktop screenshot comparison was unavailable in this run.

## Direct-owner wiring at the application composition root (2026-12-06)

Reduced internal `Main.qml` forwarding by passing canvas items and palette
coordinates from `ApplicationWorkspace`, theme/controller values from their
owners, and selection, editing, document, plot, event, and viewport states
directly from `ApplicationState`. Root aliases remain available for the
existing integration surface, while normal component wiring now follows the
state ownership model. The macOS Release GUI target builds, and focused
built-in switching, palette component-drop, and theme-consistency workflows
pass (3/3). Linux and Windows validation remain pending.

## Remove duplicate network-classification alias (2026-12-06)

`ApplicationActions` and `CanvasContextMenus` now read the cached C++ example
classification directly from `NetworkDocumentState`. Removed the redundant
`Main.qml` alias that forwarded the same value back into those components.
The macOS Release GUI target builds; Linux and Windows validation remain
pending.

## Shared shortcut menu item (2026-12-06)

Extracted the File menu's three shortcut-bearing rows into
`ShortcutMenuItem.qml`. A single component now owns fixed-column shortcut
alignment, text elision, and highlighted/normal colors instead of repeating
that presentation logic in `ApplicationHeader.qml`. The macOS Release GUI
target builds; Linux and Windows validation remain pending.

## Remove root-window theme verifier bridge (2026-12-06)

`Main.qml` no longer provides a theme-palette snapshot helper used only by
verification. The theme consistency verifier reads the root's public theme
colors and queries `CanvasGeometryState` for the same bus/load tints used by
the canvas delegates. The macOS Release target builds and the focused theme
workflow passes (1/1). This reduces test-only root coupling; Linux and Windows
validation remain pending.

## Shared spatial index for layout obstacles (2026-12-06)

Introduced `DpsimTopologySpatialIndex::RectangleIndex` and used it for both
SVG-aware component placement and route lead clearance. Candidate component
placements inspect only rectangles sharing spatial buckets with the candidate
instead of walking all placed geometry; connection routing retains its
axis-aligned segment/rectangle narrow-phase check. The macOS Release target
builds, and benchmark switching, layout persistence, IEEE9/39/118 layout/zoom
stress, and imported-C++ layout workflows pass (4/4). No end-to-end speedup is
claimed. Linux and Windows validation remain pending.

## Direct bus-degree accumulation in layout (2026-12-06)

`DpsimTopologyBusLayout` now counts a device against only its unique incident
bus IDs rather than comparing that device with every bus. The same three
references (`from`, `to`, `bus`) preserve the prior rule that one device adds
at most one degree to a given bus. Hash lookup makes this adjacency/counting
stage expected linear in the number of device endpoints instead of
buses-times-devices. The macOS Release target builds; layout-persistence,
IEEE9/39/118 layout/zoom stress, and imported-C++ layout workflows pass (3/3).
No end-to-end speedup is claimed; Linux and Windows validation remain pending.

## Platform-specific behavior boundary audit (2026-12-06)

OS-specific GUI behavior is contained in the path/package resolver
(`GuiPaths`), process-tree adapter (`GuiProcessControl`), macOS Dock setup
(`GuiPlatformIntegration`), and optional platform metrics. No other POSIX
process or dynamic-library calls were found in the GUI source. Dock setup now
uses Qt's `Q_OS_MACOS` macro instead of the compiler-specific `__APPLE__`.
The macOS Release target builds; this audit is not a native Linux or Windows
validation, which remains pending.

## Shared editable-parameter support policy (2026-12-06)

Property editability and accepted updates now share the same component/key
support policy for built-in/imported loads, sources, lines, and shunts, plus
IEEE9 base components. CIM transformer support continues to use its existing
shared key definition. Updated the CIM canvas verifier to invoke the current
controller edit action instead of a removed `Main.qml` forwarding method.
The macOS Release target builds; focused power-flow-role, IEEE9/39/118 CIM
canvas, and Network Library IEEE9 DP/EMT workflows pass (6/6). This removes
policy drift without expanding the supported CIM parameter surface. Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Result CSV validation scan allocation reduction (2026-12-06)

The result reader's initial row-count pass now token-scans delimiters and
parses only the time column and available voltage/current validation columns,
avoiding per-cell string allocations across every row. The macOS Release GUI
target builds and the focused CSV result-sampling workflow passes (1/1). This
reduces allocations in the validation pass; no end-to-end timing improvement
has been measured. Linux and Windows validation remain pending; the Dock app
bundle was not refreshed.

## Current macOS large-network responsiveness snapshot (2026-12-06)

The focused offscreen stress workflow completed for IEEE9/39/118. IEEE118
measured 3.48 s for layout, 522 ms for the zoom/pan batch, 7 ms maximum Canvas
JavaScript paint, 37 ms maximum combined interaction iteration, a 107 ms
maximum GUI heartbeat gap, and 486 MiB peak process RSS. This single run is not
a controlled benchmark. Canvas JavaScript paint was not the dominant measured
stall; native visible-session and Linux reproduction remain open.

## Network Library topology preview fidelity (2026-12-06)

Removed the fallback that positioned buses around a circle when real preview
coordinates were unavailable. The library now renders only supplied bus and
connection geometry and labels an unusable preview rather than drawing a
misleading ring. The macOS Release target builds, and the IEEE9 Network Library
DP/EMT open-and-run workflows pass (2/2). Linux and Windows validation remain
pending; the Dock app bundle was not refreshed.

## Network Library entry routing ownership (2026-12-06)

Moved Network Library row interpretation from the root window into
`ProjectDocumentActionState`. The document owner dispatches example, CIM,
starter, and saved-project actions; the root handles only the window-close
signal. The macOS Release target builds, and the actual IEEE9 Network Library
DP and EMT run workflows pass (2/2). Linux and Windows validation remain
pending; the Dock app bundle was not refreshed.

## Large-network IEC low-zoom rendering (2026-12-06)

IEC symbol delegates now use the same 8% zoom boundary as the canvas's
compact busbar/component rendering. Detailed SVG delegates and labels are
inactive below that threshold, preventing overlap between both rendering
levels. The symbol-assets workflow verifies that both delegate types are
inactive below the threshold before checking the detailed rendered assets. The
macOS Release target builds and the focused workflow passes (1/1). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Shared electrical-symbol style state (2026-12-06)

IEC/IEEE symbol-style selection is now derived in `ApplicationState` from the
controller preference. Canvas and settings views use that shared value,
removing the root-window method and duplicate workspace calculation. The
macOS Release target builds, and focused canvas-settings and symbol-assets
workflows pass (2/2). Linux and Windows validation remain pending; the Dock app
bundle was not refreshed.

## Canvas glyph-scale ownership (2026-12-06)

Moved the large-network inverse-zoom glyph scale policy out of `Main.qml` and
into `ApplicationState`, where it derives from the shared view and canvas
state. The renderer, connection geometry, and symbol delegates use the same
value. The macOS Release target builds, and focused component-port,
large-network interaction, and symbol-asset workflows pass (3/3). Linux and
Windows validation remain pending; the Dock app bundle was not refreshed.

## Scheduled-event lifecycle ownership (2026-12-06)

Scheduled-event creation, removal, and field updates now go through the
`ScheduledEventsState` owner. The Events popup and canvas context menu share
that lifecycle boundary. The macOS Release target builds, and focused EMT
canvas UI and inverter setpoint-event workflows pass (2/2). The reported Linux
Auto-Layout/zoom freeze has not been reproduced on Linux; Linux and Windows
validation remain pending.

## Scheduled-event edit ownership (2026-12-06)

Scheduled event target, parameter, unit, value, and switch edits now use the
`ScheduledEventsState` owner. The state read-back check compares numbers
numerically and identifiers as strings. Unused event, configuration, and
component-name functions were removed from `Main.qml`. The macOS Release GUI
target builds; focused EMT canvas UI and inverter setpoint-event workflows
pass (2/2). Linux and Windows validation remain pending; the Dock app bundle
was not refreshed.

## Direct project workspace persistence ownership (2026-12-06)

Removed the root-window forwarding methods for project workspace capture,
restore, persistence, and delayed canvas persistence. Application lifecycle
handlers call `ProjectWorkspaceState` directly, and the plot-workspace
verifier exercises its `currentState` and `restore` operations on that owner.
The macOS Release target builds, and focused layout-persistence and
plot-workspace workflows pass (2/2). Linux and Windows validation remain
pending; the Dock app bundle was not refreshed.

## Direct palette, context-menu, and project-action ownership (2026-12-06)

Removed the remaining `Main.qml` forwarding layer for palette operations,
canvas context menus, and project document actions. QML and C++ callers now
invoke `ComponentPalettePanel`, `CanvasSelectionState`,
`CanvasContextMenus`, and `ProjectDocumentActionState` directly. The macOS
Release target builds, and the focused component-drop, EMT canvas UI,
large-network interaction, and power-flow-role workflows pass (4/4). Linux
and Windows validation remain pending; the Dock app bundle was not refreshed.

## Canvas state API cleanup (2026-12-06)

Removed the remaining `Main.qml` forwarding methods for canvas editing,
selection, geometry, viewport, palette placement, and event queries. QML and C++
callers now use the owning state objects directly; the application zoom filter
receives `CanvasViewportState` rather than calling a root-window method. The
layout/zoom verifier uses a fixed windowed size for offscreen execution. The
macOS Release target builds, and the focused component, EMT canvas, layout/zoom,
large-network, symbol, C++ import, and CIM canvas group passes (7/7). The
visible Linux freeze and native Linux/Windows behavior remain pending.

## Plot signal picker grouping and bus ordering (2026-12-06)

The plot workspace picker groups signals into foldable quantity categories and
orders numbered bus signals numerically without adding a heading for each bus.
RMS node voltages display as concise `Bus N` entries; bus-specific component
signals retain identifying detail. The plot-workspace verifier checks category
folding, no per-bus groups, and Bus 1/2/10 order. The macOS Release target
builds and the focused plot-workspace workflow passes (1/1). Linux and Windows
validation remain pending.

## Network document snapshot ownership (2026-12-06)

Removed `Main.qml` forwarding methods for bus and component snapshots. The
`NetworkDocumentState` object owns the snapshots; C++ GUI verifiers access that
owner through a shared helper instead of depending on root-window methods.
Related verifiers now call the canvas connection/document state directly, and
the overview symbol check verifies effective screen scale. The macOS Release
target builds; the focused component, canvas, symbol, rotation, and import
group passes (8/8). Fresh Network Library IEEE9 DP and EMT runs pass (2/2).
Linux and Windows validation remain pending.

## IEEE9 Network Library run-button refresh (2026-12-06)

After asynchronous built-in CIM loading, the run control could remain disabled
even though the topology was runnable. Its binding called the C++ eligibility
function without directly depending on the selected template and network
configuration, so QML had no model-change dependency to refresh. Added a
reactive eligibility property that observes those properties and keeps the
shared controller policy. Focused end-to-end checks load IEEE9 through the
Network Library, activate the actual Run button, and verify DP and EMT PF
initialization (2/2). The macOS Release GUI target builds; Linux and Windows
validation remain pending.

## Plot-state ownership (2026-12-06)

Removed the root-window forwarding layer for plot results and plot workspace
operations. Application result delivery now records and publishes snapshots
through `PlotWorkspaceState`; plot views and focused verifiers call the plot
state owners directly. The macOS Release GUI target builds. The focused
plot-workspace and IEEE9 DP/EMT initialization checks pass (3/3). Linux and
Windows validation remain pending.

## Canvas geometry ownership (2026-12-06)

Removed the root-window forwarding methods for bus and component symbol
geometry. Rendering delegates already consume `CanvasGeometryState` directly;
the focused C++ verifiers now query that owner through the application's
explicit `canvasGeometryState` alias. The macOS Release GUI target builds, and
benchmark rotation, component-port connection, and SVG symbol checks pass
(3/3). Linux and Windows validation remain pending.

## Shared GFM cutoff-unit conversion (2026-12-06)

The shared GFM controller scaler converts the editor's reactive-droop cutoff
from Hz to rad/s once. DP, EMT, and generated EMT source consume that same
scaled value. The focused scaling CTest inspects emitted EMT C++ and verifies
that 2.5 Hz is written as `2π·2.5` rad/s. It passes locally (1/1), and the DP
runner, EMT runner, and source-generator translation units compile. The test
is included in the shared macOS/Linux/Windows workflow; hosted results remain
pending. Long-run GFM tracking is still unresolved.

## Controller error-notification boundary (2026-12-06)

`ApplicationControllerBindings` now bridges the controller's
`errorRaised` signal to the application root, which owns opening the error
dialog. This keeps controller-to-view notification wiring with the existing
controller binding component instead of adding another direct controller
connection in `Main.qml`. The QML lint target completed and the focused
simulation-error-details workflow passes (1/1). Linux and Windows validation
remain pending. The lint target also relinked the build-tree `.app` executable
as a dependency; it did not install or package the application.

## Deduplicate A* cell search state (2026-12-06)

`DpsimTopologyRouter` stores one search state per grid cell because path cost
and legal moves are independent of arrival direction. Bounded searches use a
dense cell-to-state index, with a Qt hash fallback for large search rectangles.
Connection routing also skips candidates whose Manhattan lower bound cannot
beat the best route found so far. A native macOS sample had identified route
search as the largest layout worker hotspot. The macOS Release target builds,
and layout-persistence, layout/zoom stress, and imported-C++ layout/rotation
checks pass (3/3). In the same offscreen stress workflow, IEEE118 layout
measured 3.6 s versus 6.5 s before the A* changes; the 16-update layout burst
measured 1.7 s versus 4.2 s. These local workflow measurements are not
controlled benchmarks. Linux and Windows validation remain pending.

## Cached bus placement inputs (2026-12-06)

`DpsimTopologyBusLayout` now precomputes bus device counts and branch
adjacency once, then reuses settled bus obstacle bounds while resolving
candidate positions. This preserves the deterministic ordering and existing
collision/connectivity rules while removing repeated whole-device scans from
sorting and candidate checks. The macOS Release GUI target builds and the
IEEE9/39/118 layout/zoom stress workflow passes, including 20 layout requests,
zoom/pan, repeated runs, and persistence. The measured IEEE118 layout was
6.5 s in one post-change run versus 6.9 s in the preceding run; this is not a
controlled benchmark, so it does not establish a speedup. Linux and Windows
validation remain pending.

## Canvas renderer extraction (2026-12-06)

Moved the Canvas paint implementation and its stress-paint measurements from
`NetworkCanvasView.qml` to `NetworkCanvasRenderer.qml`. The renderer receives
explicit model, geometry, edit, selection, viewport/grid, and appearance
inputs. `NetworkCanvasView` preserves its public canvas aliases and the
renderer preserves the `networkCanvas` object name used by interaction and
performance verifiers. The macOS Release target builds; component-drop, EMT
canvas UI, large-network interaction, and layout/zoom stress workflows pass
(4/4). Linux and Windows validation remain pending.

## QML presentation cleanup and GFM validation message (2026-12-06)

Reformatted `NetworkCanvasView.qml` and `PropertiesEditor.qml` consistently
with the QML tab style, improving readability across the canvas renderer and
property editor. GFM generation validation now describes supported virtual
impedance and filter parameters; the EMT canvas verifier asserts the current
power-filter cutoff diagnostic. The macOS Release GUI target builds, and the
component-drop, large-network interaction, and EMT canvas UI workflows pass
(3/3). Linux and Windows validation remain pending.

## GFM voltage-loop bandwidth experiment (2026-12-06)

A controlled 0.9 s P-only DP/EMT run at 25 μs / 10 μs with 100 Hz voltage
bandwidth still fails tracking: tail P is 3.390/3.405 kW, tail Q is
−24.45/−24.43 kvar, and peak |Q| is 52.96/52.91 kvar. The 100 Hz setting
increases reactive excursion relative to the reference-bandwidth run; this
rejects a simple low-voltage-bandwidth explanation. No model gain or equation
was changed. Long-run GFM behavior remains open.

## DP GFM electrical-state logging (2026-12-06)

When GFM controller logging is enabled, the DP model now exposes capacitor
voltage, grid current, and filter current in dq coordinates, matching the
electrical-state detail already available from EMT. The GFM diagnostic verifies
all 17 controller/electrical state series in both domains and reports their
event trajectory. At 0.855 s, DP swing angle has advanced to 0.438 rad while
the reconstructed converter-command angle remains near 0.047 rad; capacitor
voltage has moved to 291/−139 V dq. This narrows the unresolved P-step issue to
the coupling between swing angle and voltage/current control dynamics. No
controller equation was changed on this evidence alone. The macOS GUI target
builds; Linux and Windows validation remain pending.

## Shared GFM scaling references (2026-12-06)

Moved the GFM reference voltage, power, frequency, and reference filter values
into `GfmParameterDefaults`; the physical-parameter scaler now uses those
shared declarations for DP and EMT network builders. Existing reference values
are preserved. The macOS Release GUI target builds and the focused
`dpsim-gui-network-validator` workflow passes (1/1). The grid-connected P-step
instability remains open; Linux and Windows validation are pending.

## Built-in network component canvas parity (2026-12-06)

`CanvasModel` now projects configured current sources, switches, resistors,
and one-terminal passive devices into the shared network canvas. Built-in
rotation lookup recognizes the same configuration collections, while diagram
rotation remains separate from electrical values. The macOS GUI target builds;
the focused benchmark rotation, Blank Canvas component-drop, and loaded-C++
import/layout workflows pass (3/3). Linux and Windows validation remain
pending.

## Plot-result decision ownership (2026-12-06)

Logged-signal default selection, component-to-signal selection, and the
mode-dependent result metric reset now live in `PlotResultState`. The existing
controller-binding component forwards mode changes without adding a GUI item
to the Qt object graph. The macOS GUI target builds, and the focused
plot-workspace workflow verifies default and component-specific signal
selection (1/1). Linux and Windows validation remain pending.

## Exact C++ import source identity (2026-12-06)

External C++ imports now reuse an executable catalog entry only when the
selected canonical path matches a source under `Imported` and its target is
declared in `Imported/CMakeLists.txt`. Same-name external files and sources
without an executable target retain their actual source text in the read-only
model. The focused collision/orphan/checkout-import regression and the
existing `cpp-import-path` workflow pass with the macOS GUI build; Linux and
Windows validation remain pending.

## Complete GFM preflight parameter validation (2026-12-06)

The shared GFM parameter boundary now validates positive inertia and
controller bandwidths, non-negative damping and droop values, and finite,
supported direct filter parameters. Its network-validator regression rejects
zero voltage bandwidth and infinite filter inductance before model assembly.
The macOS GUI target builds and the focused network-validator workflow passes;
Linux and Windows validation remain pending.

## Network source catalog state ownership (2026-12-06)

Grouped `DpsimSimulationAdapter` and the selected DPsim C++ source root in
`GuiSourceCatalogState`. The controller's template queries, async run and
preview snapshots, C++ import/export, and integrated-example registration now
read through one source-catalog owner. Checkout scanning and C++ example
registration are encapsulated by that boundary. Refresh replaces only
checkout-integrated entries, preserving C++ sources imported or exported in
the current session. The full macOS GUI target links successfully, and the
focused catalog unit test plus C++ import-path workflow pass (2/2). Linux and
Windows validation remain pending. No app bundle was refreshed.

## Edit-history initialization guard (2026-12-06)

The initialization guard now belongs to `GuiEditHistoryState` alongside the
undo snapshot, restore, and batch state. Project dirty-state suppression,
undo snapshot recording, and initial-layout log suppression retain their
existing behavior. `GuiController` no longer carries an unrelated standalone
initialization flag. Whitespace validation passes, and the controller,
document, and layout translation units compile successfully.

## GFM P-step trajectory recheck (2026-12-06)

A bounded 0.9 s P-only diagnostic with 50 μs DP and EMT steps reproduces the
loss of the operating point in both solvers. At the run tail, DP/EMT P is
4.41/4.38 kW and Q is −3.47/−3.60 kvar at 50.22 Hz; at 0.855 s the DP
internal-to-bus angle separation is 0.448 rad. The close solver agreement
supports continuing the investigation in shared angle/power control dynamics.
An optional line-inductance override was added to the diagnostic. Raising the
test feeder inductance from 1 mH to 5 mH preserves the same failure (DP/EMT P
4.31/4.31 kW, Q −3.88/−3.88 kvar, frequency 50.223 Hz, angle separation
0.456 rad), so the failure is not explained by that feeder's low inductance.
No gain/sign/default changes are justified by these traces.

## Examples-off CI test selection (2026-12-06)

The shared platform workflow intentionally configures with
`DPSIM_BUILD_EXAMPLES=OFF` to avoid building and packaging the full standalone
C++ example catalog. Both `cpp-import-path` and `cpp-layout-plots` require a
generated C++ target, so those runtime workflows are registered only when
examples are enabled. C++ source identity, target-declaration, export, and
read-only import checks remain in the lightweight matrix; imported-example
preview and execution require an examples-enabled platform run and remain
pending there.

## Controller feedback state ownership (2026-12-06)

Controller status text, error details, and structured activity entries now
share the `GuiControllerFeedbackState` owner. Status readers and asynchronous
simulation/project/import/export completions still expose and emit the same
QML-facing properties and signals; the feedback state now owns log retention
and error clearing. The macOS GUI target builds, and focused activity-severity
and simulation-error-details workflows pass (2/2). Linux and Windows
validation remain pending.

## Plot workspace state ownership (2026-12-06)

The saved plot-workspace snapshot now has an explicit `GuiPlotWorkspaceState`
owner, matching the controller's other lifecycle aggregates. The QML-facing
`workspaceState` property remains a `QVariantMap`; project fingerprints,
save/load and modified-state updates read the same owned value. The macOS GUI
build and focused plot-workspace plus project-persistence checks pass. Linux
and Windows validation remain pending.

## Topology-preview cancellation ownership (2026-12-06)

The preview cancellation token now lives in `GuiControllerLongOperationState`
with the previewing flag, keeping launch and controller-destruction handling
under one lifecycle owner. The macOS GUI target builds, and the focused
loaded-C++ preview/import workflow passes (1/1). Linux and Windows validation
remain pending.

## Rotation shortcut focus behavior (2026-12-06)

The large-network interaction verifier now checks the actual `R` action with a
component-name TextField focused and with canvas focus. The editor prevents
rotation; canvas focus rotates the selected Blank Canvas component by 90°.
The focused macOS workflow passes (1/1); Linux and Windows validation remain
pending.

## Shared GFM parameter defaults (2026-12-06)

GFM default values now have one definition in `GfmParameterScaling.h` and are
consumed by the Blank Canvas catalog, validation, DP/EMT network builders, and
generated EMT C++ source. This removes silent drift between the values shown
in the editor and those used when fields are absent. The macOS Release GUI
build and focused EMT Canvas UI workflow pass (1/1); Linux and Windows
validation remain pending.

## Theme preference persistence (2026-12-06)

The selected Light, Dark, or System theme is now stored and loaded through
`QSettings`; unknown values fall back to System, and the controller ignores
unsupported assignments. The macOS GUI target builds. Settings-store,
canvas-settings, logging-settings, and theme integration checks pass (4/4).
Linux and Windows validation remain pending.

## UI preference ownership (2026-12-06)

`GuiUiPreferencesState` now owns theme, canvas appearance scales, symbol style,
and logging options. The existing QML-facing properties remain unchanged;
settings persistence, project serialization, and simulation launch consume the
same preference value. The macOS GUI target builds, and focused canvas,
logging, and theme checks pass (3/3). Linux and Windows validation remain
pending.

## Edit-history ownership (2026-12-06)

`GuiEditHistoryState` now owns the undo stack, snapshot merge epoch, last
editor snapshot, and transient restore/batch guards. Existing controller
undo/redo accessors and project-edit behavior are preserved. The macOS GUI
target builds and the focused undo/redo workflow passes (1/1); Linux and
Windows validation remain pending.

## Controller long-operation state (2026-12-06)

Grouped preview, CIM/C++ import/export, and result-export flags in
`GuiControllerLongOperationState`. The existing QML-facing getters, property
names, signals, and operation transition sites remain stable. The macOS Release
target builds, and focused loaded-C++ and bundled IEEE9 CIM import workflow
checks pass (2/2). Linux and Windows validation remain pending.

## Grid-connected GFM P-step remains open (2026-12-06)

A current two-second combined-setpoint run reproduces loss of synchronism in
both DP and EMT: after a 5-to-10 kW active-power reference step and a later
2 kvar reactive-power step, tail output is about 3.98 kW and 68.9 kvar at
50.283 Hz in both domains. Their traces closely match, so the remaining defect
is in shared GFM control behavior rather than a DP-versus-EMT discrepancy. A
separate P-only diagnostic also loses the operating point, reaching about
6.47 kW and 68.1 kvar. Disabling Q droop does not prevent the early P decline;
grid-current feedforward at 1.0 produces non-finite states; 0.3 Ω and 2.0 Ω
virtual-reactance checks improve the early tail only slightly. No controller
default was changed without a stable result. A shortened 1.0 s P-only trace
confirms both solver events are applied, then shows rapid divergence in both
models: P reaches only 5.03 kW before falling to 1.58 kW, Q reaches -9.50 kvar,
and the internal-to-bus angle separation grows to 0.615 rad. This shifts the
next investigation from event dispatch to shared angle/power dynamics. A
temporary inversion of the active-power error sign was worse in both domains:
the 1.0 s tail fell to 2.20 kW with +7.79 kvar and 49.704 Hz, so that
experiment was reverted. Further GFM investigation remains open; Linux and
Windows validation are pending.

## GUI test-registration module (2026-12-06)

Moved standalone focused-test target definitions and GUI verifier CTest
registration into `gui/cmake/GuiTests.cmake`, reducing the GUI target file
while retaining one shared CMake build. CMake regeneration and the macOS
Release GUI build pass; CTest still registers the environment, canvas-settings,
and C++ import-path workflows, and environment/canvas-settings checks pass
(2/2). Linux and Windows configure/build validation remain pending.

## Child-process runtime environment boundary (2026-12-06)

`GuiProcessEnvironment` now centralizes runtime environment preparation for
standalone C++ examples, topology previews, and generated EMT cases. On
Windows it adds the GUI's application directory to the child's `PATH`, where
the packaged DPsim runtime DLLs are installed; non-Windows environments are
left unchanged. The macOS Release GUI target builds and the focused
environment-policy CTest passes (1/1), with simulated Windows path semantics.
Native Windows runtime validation remains pending.

## Portable CGMES ZIP extraction boundary (2026-12-06)

`GuiZipArchive` now checks extracted paths using a Qt relative-path boundary,
avoiding native-separator assumptions in the previous absolute-path prefix
comparison. The ZIP test exercises a backslash-separated profile entry; the
macOS Release target and ZIP extraction/security CTest pass. Native Windows
validation remains pending.

## Simulation-result lifecycle ownership (2026-12-06)

Completed result data and validation-component highlights now belong to
`GuiSimulationResultState`. `invalidateResults()` clears both values and emits
the corresponding change signals, including after model-mode/template changes;
the C++ read-only import path no longer clears results before invalidation can
notify the UI. The macOS Release target and focused network-validator,
sequential-run, and plot-workspace checks pass. Linux and Windows validation
remain pending.

## Reuse immutable symbol geometry during routing (2026-12-06)

The topology router now computes per-component symbol/label bounds and port
anchors once per layout and reuses them during obstacle checks and route
candidate evaluation. The macOS Release target builds; layout persistence and
layout/zoom stress pass (2/2). The repeated IEEE118 stress measurement remains
about 6.8 s for layout, with 33 ms maximum UI heartbeat and 3 ms maximum Canvas
paint, so this single-host sample does not establish an overall speedup. Linux
and Windows validation remain pending.

## CIM transformer edit-policy ownership (2026-12-06)

`CimTransformerParameterEditor` now owns the editable parameter key set, and
`ComponentParameterEditor` delegates its imported-CIM editability query to the
same policy used for mutation. The duplicated CIM transformer key list was
removed. macOS Release build plus IEEE9/IEEE118 canvas and IEEE118
parameter-overview checks pass (3/3); Linux and Windows validation remain
pending.

## Authoritative model-session state (2026-12-06)

`GuiModelSessionState` owns the canonical network/simulation configuration,
source/template identity, and solver mode. `GuiController` retains its existing
properties and invokables, and all controller implementation units consume the
same model state. The macOS Release target builds; project persistence,
sequential runs, C++ import, and IEEE9 CIM import checks pass (4/4). Linux and
Windows validation remain pending.

## Topology layout-state ownership (2026-12-06)

Layout selection and caches, applied-configuration tracking, coalesced and
deferred requests, worker accounting, and topology restoration are grouped in
`GuiTopologyLayoutState`. The controller continues to expose its established
layout interface. macOS Release build plus layout persistence, zoom stress, and
imported-C++ layout checks pass (3/3); Linux and Windows remain pending.

## Simulation run-state ownership (2026-12-06)

Active run identity, run sequence, progress, running status, and cancellation
token are grouped in `GuiSimulationRunState`. The controller continues to
expose the same Qt/QML properties and signals, while its split implementation
files share one lifecycle value. macOS Release build and focused run/persistence
checks pass (2/2); Linux and Windows validation remain pending.

## Project document-session ownership (2026-12-06)

Project identity, fingerprint, edit revision, modified state, recovery flags,
and save/load lifecycle now belong to `GuiProjectSessionState`. The existing
controller properties and signals stay stable while project, import, and
simulation paths use this shared document state. macOS Release build and
focused persistence/recovery checks pass (2/2); Linux and Windows remain
pending.

## Shared platform packaging boundary (2026-12-06)

GUI install and deployment rules now live in `gui/cmake/GuiPackaging.cmake`,
separate from the shared executable and QML target definition. The platform
branches remain within one CMake build system. The macOS Release GUI target
build passes after extraction; Linux and Windows validation remain pending.

## Scheduled-event view dependency boundary (2026-12-05)

`ScheduledEventsPopup` now receives `ScheduledEventsState` directly for event
availability, target/parameter options, and unit formatting. Those event-view
helpers no longer pass through `Main.qml`; the root keeps only the
event-target bridge still used by context-menu actions and existing verifiers.
The macOS Release target builds, and focused EMT Canvas UI and IEEE118 CIM
canvas checks pass (2/2). Linux and Windows validation remain pending.

## Shared popup visibility state (2026-12-05)

Events and Settings popup-open flags now live in `ApplicationState`, which
composes the application's shared UI state; `Main.qml` retains aliases for the
header and popup bindings. The macOS Release target builds, and focused
canvas-settings and EMT Canvas UI CTests pass (2/2). Linux and Windows
validation remain pending.

## Project document-action state ownership (2026-12-05)

`ProjectDocumentActionState` now owns pending new/open/template/CIM/C++
requests, loading text and visibility, and the close-after-save flag alongside
the action dispatch logic. Its asynchronous branches update their own loading
state. `Main.qml` and project dialogs retain their established property names
through aliases. The macOS Release target builds, and focused project
persistence, C++ import-path, and IEEE118 CIM canvas checks pass (3/3). Linux
and Windows validation remain pending.

## Panel and parameter-table state ownership (2026-12-05)

`ProjectWorkspaceState` now owns the left/right panel and results-dock expanded
state that it snapshots and restores. `ParameterTableState` owns the overview
window visibility and selected category used by its filtering logic. The main
window retains its established property names as aliases, so panel controls,
project persistence, and parameter-table callers keep their current interface.
The macOS Release target builds, and focused project-persistence and IEEE118
parameter-overview checks pass (2/2). Linux and Windows validation remain
pending.

## Plot-workspace state ownership (2026-12-05)

`PlotWorkspaceState` now owns workspace visibility, grid dimensions, maximized
tile, synchronized-x setting, export path, and saved-layout selection and
name, in addition to plot runs and tile configuration. Its layout, export, and
snapshot methods update their own state directly. Root aliases preserve the
interfaces used by project persistence, the plot window, and tile delegates.
The macOS Release target builds, and focused project-persistence,
sequential-run, and plot-workspace CTests pass (3/3). Linux and Windows
validation remain pending.

## Plot-result selection state ownership (2026-12-05)

`PlotResultState` now owns the selected result metric and primary/secondary
logged-signal indices alongside its series and unit calculations. Its methods
read that state directly, while `ApplicationState` and `Main.qml` keep the
existing property aliases used by result controls. The macOS Release target
builds, and focused sequential-run and plot-workspace CTests pass (2/2). Linux
and Windows validation remain pending.

## Canvas selection state ownership (2026-12-05)

`CanvasSelectionState` now owns the selected bus/component identity, display
labels, and copied-component identity used by its selection and clipboard
actions. `ApplicationState` and `Main.qml` expose aliases for existing canvas,
properties-panel, and action callers, keeping one state source without changing
their interface. The macOS Release target builds, and focused Blank Canvas,
built-in, imported C++, and imported CIM interaction checks pass (5/5). Linux
and Windows validation remain pending.

## Workspace-persistence lifecycle boundary (2026-12-05)

`ProjectWorkspaceState` now owns the debounced canvas-persistence timer and the
ready/applying/persisting lifecycle alongside the snapshot and migration logic.
`Main.qml` retains compatibility entry points and delegates persistence
requests; its autosave and restore behavior continue to use the same lifecycle
state. The macOS Release target builds and the focused project-persistence
CTest passes. Linux and Windows validation remain pending.

## CIM linear transformer phase shifts (2026-12-05)

CGMES `PhaseTapChangerLinear` positions now map to the shared transformer
`phaseShiftRad` value, appear in the CIM transformer parameter editor, and are
written back as a linked phase tap changer during export. Unsupported phase
tap changer classes are logged and left unapplied. The focused IEEE9, IEEE39,
and IEEE118 CIM import verifiers edit a transformer phase shift, export the
network, confirm the value survives re-import, and compare PF voltage angles
with the phase cleared to verify that the value affects the electrical
solution (3/3); the macOS Release GUI target builds. EMT still reports nonzero
transformer phase as unsupported by its current model, and Linux/Windows
validation remains pending.

## CIM profile-assessment boundary (2026-12-05)

CGMES profile URI classification, supported release checks, RDF schema
compatibility warnings, and the resulting assessment status now belong to
`DpsimCimProfileAssessment`. `DpsimCimNetworkAdapter` consumes the typed
assessment and retains equipment/topology conversion. Existing macOS CIM
import, IEEE118 canvas, and parameter-overview workflows pass (3/3); Linux and
Windows runtime validation remain pending. A QML import-scan warning was
observed on a prior parallel build; Qt creates that scan target in a deferred
finalizer, so the attempted target-order dependency was removed rather than
recorded as a fix.

## Shared component-parameter labels (2026-12-05)

The component details panel now calls the same parameter-label mapping as the
Parameter Overview instead of maintaining a smaller local map. This keeps the
name for an electrical field consistent across both views and routes newly
added parameters through one presentation boundary. The macOS Release GUI
build and focused IEEE118 CIM parameter-overview workflow pass; Linux and
Windows runtime validation remain pending.

## Portable read-only C++ project round-trip (2026-12-05)

Read-only C++ imports use a hidden registered template so saved projects pass
the same template validation as other documents. Loading this type bypasses the
standalone-topology preview path. Source text remains embedded in project
configuration, while the originating machine's absolute source path is
omitted. The focused `cpp-readonly-import` CTest saves a project, removes the
original source, reloads the project, and checks exact source export. The macOS
Release build and test pass. This case is source-only and non-simulatable
without `SystemTopology`; Linux and Windows validation remain pending.

## Shared application state composition (2026-12-05)

`ApplicationState.qml` now owns the independent canvas, editing, geometry,
selection, parameter, plotting, event, and project state objects. `Main.qml`
supplies the shared host/controller and keeps the established public aliases,
while `ApplicationWorkspace.qml` owns the visual shell. The macOS Release build
and focused component-drop, project-persistence, and plot-workspace checks pass
(3/3). Linux and Windows validation remain pending.

## Plot workspace state interface (2026-12-05)

The plot window and tile delegates now receive `PlotWorkspaceState` directly for
plot-specific behavior, including tile configuration, overlays, range handling,
run labels, saved layouts, and export. Theme and shell-level presentation still
come from the host window. This narrows the dependency from plot UI to the
application root without duplicating state logic. The macOS Release build and
focused plot-workspace CTest pass; Linux and Windows validation remain pending.

## Main workspace composition boundary (2026-12-05)

The root `Main.qml` now delegates its header, primary split workspace, results
dock, and status bar to `ApplicationWorkspace.qml`. The host window remains the
owner of global actions and document/application state; it passes those through
an explicit workspace interface and exposes compatibility aliases for canvas
and palette access. The macOS Release build and focused component-drop and
layout/zoom stress GUI checks pass (2/2). Linux and Windows validation remain
pending.

## Controller startup command boundary (2026-12-05)

Controller-dependent startup handling now lives in
`GuiControllerStartupDispatcher`: canvas-settings verification, optional C++ or
built-in initial network selection, and benchmark-layout export remain in
their original order. `main.cpp` keeps application lifecycle and the QML
engine composition. The macOS Release target builds, the focused
`canvas-settings` CTest passes, and `--export-benchmark-layout ieee39` emits
valid layout metadata. Linux and Windows validation remain pending.

## Pre-controller command dispatch boundary (2026-12-05)

Pre-controller CLI commands now route through
`GuiPreControllerCommandDispatcher`. It owns the existing ordered dispatch for
single-instance, retention, logging, simulation, smoke, C++ example, and case
round-trip commands; `main.cpp` retains application setup, instance lifetime,
controller construction, and QML startup. Command names and handlers are
preserved. The macOS Release target builds, and focused logging-settings,
single-instance, and output-retention CTests pass (3/3). Linux and Windows
validation remain pending.

## One-terminal IEC rotation parity (2026-12-05)

IEC one-terminal component symbols and their rendered ports now apply the
stored quarter-turn after orienting toward the attached bus. Previously this
bus-facing rule ignored `rotationDeg`, so the rotate action changed project
state without visibly rotating these symbols in IEC mode. The shared
`benchmark-switching` verifier now checks the IEC source symbol and port at
90, 180, and 270 degrees; the macOS Release CTest passes (1/1). Other source-path
rotation and project-persistence checks remain recorded in the parity matrix.
Linux and Windows validation remain pending.

## GFM long-run diagnostic timestep defaults (2026-12-05)

The sustained DP/EMT GFM diagnostics now default to the previously exercised
25 μs DP and 10 μs EMT comparison steps; short transient checks retain their
5 μs DP and 50 μs EMT defaults. A focused 0.9-second P-step run completed and
reported an unresolved tracking failure: DP/EMT tail active power was 4.394/
4.414 kW against a 10 kW reference, with closely matched frequency and Q
traces. This shortens feedback for the stability investigation; it does not
change or validate controller tuning. Linux and Windows validation remain
pending.

## Large-network spatial hit lookup (2026-12-05)

Large-network component and bus picking now uses a cached 128-pixel spatial
grid in `CanvasSelectionState` instead of scanning every item for each pick.
The cache follows the current projected bus/component arrays and scene size;
existing hit radii, nearest-item ordering, and component-before-bus selection
are preserved. The macOS Release target builds and the focused
`large-network-interactions` CTest passes (1/1). This reduces candidate work
for pointer hit queries but does not establish that the overall 50 ms
interaction target has been met. Linux and Windows validation remain pending.

## CLI power-flow command boundary (2026-12-05)

The existing `--solve-ieee9-pf` command now dispatches through
`GuiSimulationCommandDispatcher` instead of keeping solver invocation and
result formatting inline in `main.cpp`. Its command name, tabular output, and
exit behavior are preserved. The macOS Release target builds and the existing
focused command is used as the behavior check; Linux and Windows validation
remain pending. No app bundle update was made.

Benchmark-layout JSON export now runs through `GuiBenchmarkLayoutCommand`,
which owns the topology rendering and file output for
`--export-benchmark-layout`; `main.cpp` keeps only command dispatch. The
existing command name and JSON schema are preserved, and failed writes now
return an explicit error. The macOS Release target builds and the dedicated
export command emits valid metadata; Linux and Windows validation remain
pending.

## Shared Graphviz plugin path resolution (2026-12-05)

Graphviz plugin lookup now lives in `GuiPaths`, which provides common candidate
resolution for the app and C++ example child processes. It recognizes the
macOS bundle, Linux library, and Windows plugin/library/bin layouts, honors
build-tree versus installed-path preference, and accepts versioned Graphviz
`configN` files. Synthetic path tests exercise all three candidate layouts and
the preference ordering; the macOS C++ import preview and path checks pass
(2/2). The macOS Release target builds. Windows runtime and Linux runtime
validation remain pending; the installed app bundle was not refreshed and
`examples/cim/` remains untouched and unexecuted.

## Shared layout-result application (2026-12-05)

Synchronous and asynchronous auto-layout now share
`GuiLayoutResultApplier` for writing rendered bus/component coordinates,
connection-port assignments, routes, and canvas dimensions into the project
configuration. The controller still owns request coalescing, stale-result
rejection, cache updates, and GUI-thread notifications. Focused tests cover
both built-in diagram and imported-C++ topology result mapping; the imported
C++ UI check also passes through the asynchronous request path (2/2). The
macOS Release target builds; Linux and Windows validation remain pending. The
installed app bundle was not refreshed, and `examples/cim/` remains untouched
and unexecuted.

## Unit-aware parameter bulk editing (2026-12-05)

Bulk parameter edits now use the engineering unit shown for the selected
components: for example, entering `4` for a parameter displayed in mH stores
`0.004 H`. The dialog preview uses the same displayed-unit arithmetic as the
edit and names the unit in its input hint. The focused EMT canvas UI verifier
applies a bulk edit through the dialog, checks both model values, then checks
undo restores the prior values. The macOS Release target builds and this
focused CTest passes (1/1); Linux and Windows validation remain pending. The
installed app bundle was not refreshed, and `examples/cim/` remains untouched
and unexecuted.

## Grounded-switch simulation and generated-case freshness (2026-12-05)

Switches connected from a network bus to ground now pass through the shared
canvas-to-case adapters for PF, DP, and EMT. PF represents a closed grounded
switch as a shunt; the DP and EMT runners connect its open terminal to
`SimNode::GND`. The dedicated EMT/ground smoke command checks that a scheduled
ground fault lowers bus voltage in both in-process DP and EMT, in addition to
the generated-EMT event path. This also covers Blank Canvas cases that
previously rejected grounded switches.

Generated EMT case builds now compare source contents and leave unchanged
source timestamps alone. When source content changes, its timestamp is moved
past the existing executable when needed, preventing coarse filesystem
timestamp resolution from reusing a stale generated binary. The induction-
motor, EMT/ground, blank EMT, and blank EMT transformer smoke workflows have
dedicated command modules rather than living inline in `main.cpp`. The macOS
Release GUI build and all four focused CTests pass (4/4); Linux and Windows
results remain pending. The app bundle was not refreshed, and `examples/cim/`
remains untouched and unexecuted.

The blank EMT transformer workflow now lives in
`BlankEmt3TransformerSmokeCommand`, and its command is registered in the
platform smoke selection. This migration also found and fixed an adapter
mismatch: a one-bus SSN capacitor or inductor is internally grounded in the
generated case model, so the in-process adapter now accepts the same
representation. The smoke uses the registered network-injection source and
the generated stable signal aliases. The macOS Release GUI build and focused
transformer smoke pass; Linux and Windows validation remain pending.

The broad blank EMT model-coverage workflow now lives in `BlankEmt3SmokeCommand`
and is selected by the platform smoke job. Its signal checks follow the
generated component aliases and share a finite/non-zero verifier across model
families. The macOS Release build and the focused regression set pass (4/4);
Linux and Windows validation remain pending.

## Benchmark switching and rotation verifier boundary (2026-12-05)

The 1,034-line `--verify-benchmark-switching` workflow now lives in
`BenchmarkSwitchingVerifier`, compiled only with the existing QML-test option.
Its built-in rotation, C++/QML port mapping, symbol geometry, and benchmark plus
bundled-CIM layout checks pass on the macOS Release build. The large-network
overview loaders instantiate only viewport-visible symbols synchronously, so
rapid template changes no longer cancel in-flight QML incubations. The focused
large-network interaction and layout/zoom stress CTests pass with this path;
Linux and Windows validation remain pending.

## Canvas selection keyboard focus (2026-12-05)

Selecting a bus or component now moves active focus from a text editor to the
canvas, allowing canvas shortcuts to act on the selection while preserving
shortcut suppression during text editing. The offscreen large-network
interaction CTest passes. A native macOS verifier invocation could not activate
its window, so direct native keyboard validation remains pending.

## C++ import/export verifier boundary (2026-12-05)

The topology-capable C++ example import loop, preview settling, topology
auto-layout, editable parameter overview, and starter-model export check now
live in `CppImportExportVerifier`. `main.cpp` keeps the existing
`--verify-cpp-import-export` dispatch. The macOS Release GUI build and its
dedicated CTest pass; Linux and Windows validation remain pending.

## Induction-motor regression command boundary (2026-12-05)

The DP/EMT induction-motor trip regression now lives in
`InductionMotorTripRegression` instead of `main.cpp`, and its existing command
is registered in CTest and the macOS/Linux/Windows functional-parity job. This
exposed and fixed a signal-name mismatch in the verifier: it now consumes the
shared result label “Mechanical speed · …” instead of searching for the raw CSV
column name. The macOS Release GUI build and focused numerical regression pass.
Remote Linux and Windows results remain pending; the installed app bundle was
not refreshed.

## CIM line shunt-conductance parity (2026-12-05)

CGMES `ACLineSegment.gch` is now carried through CIM import, the shared line
case model, PF/DP/EMT line construction, property editing, and CIM export.
Focused CIM canvas checks verify the value is editable and reaches the solver
case model; import/export/re-import checks verify it survives round trips. The
macOS Release GUI build and the default fixture plus IEEE9/39/118 canvas and
import/export checks pass (7/7). Linux and Windows validation remain pending;
the installed app bundle was not refreshed. `examples/cim/` remains untouched.

## Shared signal-unit metadata (2026-12-05)

`GuiSignalMetadata` now owns unit inference for raw solver CSV columns,
`DpsimNetworkResultReader` projections, and aggregate CSV export fallbacks.
Existing units are preserved, and raw frequency, mechanical-speed, rotor-speed,
and slip channels now use the same labels as projected results. The macOS GUI
and focused CSV test targets build; CSV export, time-series reader, and result
sampling CTests pass (3/3). The tests are part of the platform smoke selection;
remote Linux and Windows results remain pending. The app bundle is untouched.

## Canvas multidomain smoke command boundary (2026-12-05)

The SSN-only canvas multidomain fixture, translation checks, and PF/DP/EMT
numerical assertions now live in `CanvasMultiDomainSmokeCommand`; `main.cpp`
retains the same `--run-canvas-multidomain-smoke` dispatch. The existing
dedicated CTest is selected by the macOS/Linux/Windows functional smoke job.
The macOS Release build and focused CTest pass; remote Linux and Windows
results remain pending. The app bundle is untouched.

## PV-generator smoke command boundary (2026-12-05)

The PV-generator PF/DP/EMT smoke case, result assertions, and step-limit check
now live in `CanvasPvGeneratorSmokeCommand`; `main.cpp` keeps the same
`--run-canvas-pv-generator-smoke` dispatch. The macOS Release target builds,
and the focused command passes. A dedicated CTest entry is included in the
macOS/Linux/Windows platform-smoke selection; remote Linux and Windows results
remain pending. The installed app bundle was not refreshed.

## C++ example execution boundary (2026-12-05)

Registered C++ example builds/runs, topology preview, executable resolution,
and Graphviz setup now live in `DpsimCppExampleRunner`, with their own public
header and namespace. `DpsimExternalSimulationRunner` now owns only generated
Canvas EMT source builds/runs. `SimulationAdapter` remains the dispatch point,
and both workers continue using Qt process APIs. The macOS Release GUI target
builds, and focused read-only import, import/export, and import-path CTests pass
(3/3). Linux and Windows validation remain pending; the installed app bundle
was not refreshed.

## Cross-platform DP/EMT smoke selection (2026-12-05)

The shared GitHub platform matrix now includes
`dpsim-gui-dp-ph3-ssn-smoke` in its functional parity CTest selection, so the
DP/EMT three-phase SSN runner workflow is exercised on macOS, Linux, and
Windows CI. The current macOS Release build and the focused smoke passed
locally. Remote platform results remain pending; this does not count as a
completed native Windows port or three-platform validation.

## Shared scheduled-event target policy (2026-12-05)

Eligible scheduled-event targets are now computed by `CanvasEventEditor` and
exposed through `GuiController::canvasEventTargets`. `ScheduledEventsState.qml`
uses that shared result for the popup, while C++ event creation uses the same
policy. This removes duplicate C++/QML filtering for supported templates,
domains, connected buses, and component categories. The focused macOS GUI build
and network-validator CTest pass; the EMT Canvas UI verifier now checks that a
GFM target is offered in both DP and EMT. Linux and Windows validation remain
pending; the installed app bundle was not refreshed.

## DP/EMT SSN smoke-command boundary (2026-12-05)

The DP/EMT three-phase SSN simulation smoke workflow now lives in
`DpsimPh3SsnSmokeCommand` instead of `main.cpp`. The entry point retains the
same `--run-dp-ph3-ssn-smoke` command and delegates execution; simulation
fixtures and parity assertions were moved without changing their behavior. The
macOS Release target builds, and the focused network-validator and DP/EMT SSN
smoke CTests pass (2/2). The GFM setpoint integration check still exposes an
unresolved long-run numerical response and remains separate from this
command-boundary refactor. Linux and Windows validation remain pending; the
installed app bundle was not refreshed.

## EMT topology validation boundary (2026-12-05)

Canvas EMT component/configuration checks remain in
`DpsimEmt3CaseValidator`; slack selection, nominal-voltage propagation,
transformer/branch voltage compatibility, PCC feasibility, and bus reachability
now live in `DpsimEmt3TopologyValidator`. Both modules consume the shared
typed network model, keeping topology policy out of both component parsing and
generated-source orchestration. The macOS Release GUI target builds, and the
focused network-validator and EMT Canvas UI CTests pass (2/2). Linux and
Windows validation remain pending; the installed app bundle was not refreshed.

## EMT generator validation boundary (2026-12-05)

Synchronous-generator kind recognition, connection preconditions, optional
SUNDIALS capability diagnostics, and detailed generator parameter checks now
live in `DpsimEmt3GeneratorValidator`. The case parser keeps component identity,
source classification, and network assembly; topology policy remains in
`DpsimEmt3TopologyValidator`. The macOS Release GUI target builds, and focused
network-validator and EMT Canvas UI CTests pass (2/2). Linux and Windows
validation remain pending; the installed app bundle was not refreshed.

## EMT inverter validation boundary (2026-12-05)

Inverter recognition, bus-connection preconditions, P/Q range checks, and
state-space filter validation now live in `DpsimEmt3InverterValidator`.
Feasibility of PCC power is checked once by `DpsimEmt3TopologyValidator`,
after it propagates the connected bus's nominal voltage through transformers.
This avoids duplicate diagnostics and keeps feasibility policy with topology
voltage resolution. The macOS Release GUI target builds; the focused EMT Canvas,
inverter setpoint/event, and network-validator CTests pass (3/3). Linux and
Windows validation remain pending; the installed app bundle was not refreshed.

## EMT branch validation boundary (2026-12-05)

Branch kind recognition, terminal connection checks, R/L/C and transformer
parameters, switch state and resistance checks, series-RLC/line constraints,
and connectivity-graph edge construction now live in
`DpsimEmt3BranchValidator`. The case parser keeps component identity and
collection assembly; topology analysis consumes the graph built by this
validator. The macOS Release target builds, and focused EMT Canvas UI and
network-validator CTests pass (2/2). Linux and Windows validation remain
pending; the installed app bundle was not refreshed.

## EMT passive/load validation boundary (2026-12-05)

Shunt, SSN inductor/capacitor, piecewise-linear inductor, load/current-source,
and induction-motor capability and parameter checks now live in
`DpsimEmt3PassiveLoadValidator`. Case preparation dispatches each component to
its validation boundary and collects validated data in the shared network
model. The macOS Release target builds, and focused EMT Canvas UI and
network-validator CTests pass (2/2). Linux and Windows validation remain
pending; the installed app bundle was not refreshed.

## Topology grid-layout boundary (2026-12-05)

Configuration-to-topology mapping now lives in `DpsimTopologyInputBuilder`,
which converts the shared configuration into a typed snapshot. The
Graphviz-seeded grid-layout workflow lives in `DpsimTopologyGridLayout`, which
handles seed placement, bus and
component positioning, collision resolution, orientation selection, and
routed connection geometry. `DpsimTopologyLayout` is reduced to the public entry
point and imported-topology/SVG parsing; routing, meshed-core refinement, and
Graphviz process ownership remain in their dedicated modules. The macOS
Release target builds, and four focused checks pass: layout-persistence,
layout/zoom-stress, C++ import-path, and case-file round-trip (4/4). Linux and
Windows validation remain pending; the installed app bundle was not refreshed.

## Scope and baseline

Initial audit and synchronization were performed from branch `codex/gui-mvp`, commit `e34f0acbe30c88eb5c7c4e0e4d1509ad6e473cf5`. The local tree was clean before synchronization; the nine upstream commits were fast-forwarded. The current source inventory reflects the extracted component verifiers and shared quarter-turn geometry rules.

Current source sizes and responsibilities:

| File | Lines | Observed responsibility |
|---|---:|---|
| `gui/main.cpp` | 375 | Application bootstrap, pre-QML command dispatch, and final event-loop setup |
| `gui/GuiQmlVerificationDispatcher.cpp` | 537 | Post-startup GUI/QML verification command dispatch |
| `gui/GuiCaseFileRoundTripVerifier.cpp` | 494 | Integrated IEEE9 and editable-case layout, simulation-gate, editing, and project round-trip workflow |
| `gui/LayoutZoomStressVerifier.cpp` | 721 | Test-only IEEE9/39/118 interaction stress, Linux CPU/RSS telemetry, and an IEEE39 edit/simulation/plot/persistence workflow |
| `gui/ComponentDropVerifier.cpp` | 394 | Test-only palette search/drop, context placement/paste, and canvas drag-preview verification |
| `gui/ComponentPortConnectionVerifier.cpp` | 408 | Test-only rotated drag/preview/undo and blank-canvas/IEEE39 port/tap connection verification |
| `gui/UndoRedoVerifier.cpp` | 276 | Test-only document edit, component operation, event, and undo/redo verification |
| `gui/InProcessEmtCanvasVerifier.cpp` | 461 | Focused native EMT canvas mode, logging, event, generated-path, and cancellation workflow |
| `gui/GuiController.cpp` | 193 | Controller construction, shared state facade, and logging/query setup |
| `gui/Main.qml` | 1,328 | Root window, compatibility aliases, and composition of extracted QML state/panel modules |
| `gui/DpsimEmt3CaseGenerator.cpp` | 201 | EMT generated-source orchestration and result mapping |
| `gui/DpsimEmt3CaseValidator.cpp` | 158 | Canvas EMT configuration, component identity, source classification, and collection assembly |
| `gui/DpsimEmt3BranchValidator.cpp` | 239 | EMT branch, transformer, switch checks and graph connectivity construction |
| `gui/DpsimEmt3PassiveLoadValidator.cpp` | 188 | EMT shunt, passive, load, current-source and induction-motor checks |
| `gui/DpsimEmt3GeneratorValidator.cpp` | 292 | EMT synchronous-generator capability and parameter validation |
| `gui/DpsimEmt3InverterValidator.cpp` | 69 | EMT inverter capability and parameter validation |
| `gui/DpsimEmt3TopologyValidator.cpp` | 254 | EMT slack selection, bus nominal-voltage propagation, electrical topology checks |
| `gui/DpsimEmt3CaseModel.h` | 55 | Shared prepared-case settings and network model consumed by emitters |
| `gui/DpsimEmt3PowerFlowSourceGenerator.cpp` | 357 | Generated PF model setup and initial EMT bus nodes |
| `gui/DpsimEmt3BranchSourceGenerator.cpp` | 258 | EMT generated-source emission for branches, transformers and switches |
| `gui/DpsimEmt3GeneratorSourceGenerator.cpp` | 506 | EMT generated-source emission for Canvas generators |
| `gui/DpsimEmt3EventSourceGenerator.cpp` | 215 | EMT event validation and generated event-source blocks |
| `gui/DpsimEmt3GfmSourceGenerator.cpp` | 95 | GFM controller scaling and generated EMT source block |
| `gui/DpsimEmt3LoadSourceGenerator.cpp` | 171 | EMT generated-source emission for loads and passive elements |
| `gui/DpsimEmt3InverterSourceGenerator.cpp` | 97 | EMT generated-source emission for inverter models |
| `gui/DpsimEmt3RuntimeSourceGenerator.cpp` | 191 | EMT topology, logger, event, and simulation-loop source assembly |
| `gui/DpsimEmt3SourceNameNormalizer.cpp` | 60 | Collision-safe generated C++ symbol and runtime-name replacement |
| `gui/DpsimNetworkRunner.cpp` | 161 | Case parsing, PF initialization, domain dispatch, and shared dynamic result projection |
| `gui/DpsimNetworkDpRunner.cpp` | 748 | Three-phase DP model assembly, event wiring, and execution |
| `gui/DpsimNetworkEmtRunner.cpp` | 761 | Three-phase EMT model assembly, event wiring, and execution |
| `gui/DpsimTopologyLayout.cpp` | 371 | Public layout entry point and imported topology/SVG parsing |
| `gui/DpsimTopologyGridLayout.cpp` | 273 | Graphviz-seeded topology-layout pipeline orchestration |
| `gui/DpsimTopologyInputBuilder.cpp` | 121 | Maps configuration records into a validated topology snapshot for layout |
| `gui/DpsimTopologyLayoutModel.h` | 31 | Shared topology and device snapshot types for layout modules |
| `gui/DpsimTopologyGraphvizLayout.cpp` | 163 | Optional Graphviz `neato` adapter and coordinate extraction |
| `gui/DpsimTopologyMeshedCoreLayout.cpp` | 210 | Biconnected-block analysis and deterministic meshed-core force refinement |
| `gui/DpsimTopologyBackboneLayout.cpp` | 206 | Deterministic graph core extraction, cycle refinement, and radial branch placement |
| `gui/DpsimTopologyBusLayout.cpp` | 129 | Bus orientation and deterministic overlap/spacing resolution |
| `gui/DpsimTopologySymbolGeometry.cpp` | 81 | Component symbol/label bounds, terminal anchors, and segment intersection geometry |
| `gui/DpsimTopologyComponentPlacement.cpp` | 141 | Component collision resolution and terminal-corridor placement |
| `gui/DpsimTopologyConnectionRouting.cpp` | 721 | Obstacle preparation, port selection, PiLine pairing, and orthogonal routes |
| `gui/DpsimTopologyLayoutFinalizer.cpp` | 263 | Layout invariants, route validation, bounds, and normalized result construction |
| `gui/DpsimTopologyRouter.cpp` | 212 | Blocked-cell encoding and deterministic Manhattan/A* routing |
| `gui/ComponentGeometry.h` | 78 | Shared quarter-turn normalization, port-side rotation, component and busbar anchor distances, and axis rules |
| `gui/GuiLayoutOrientation.cpp` | 153 | Derives component and busbar rotation from rendered bus geometry across built-in, Blank Canvas, and imported C++ layouts |
| `gui/SimulationAdapter.cpp` | 275 | Template discovery and simulation adapter dispatch |
| `gui/ResultPlot.qml` | 503 | Plot rendering, sampling cache, zoom/pan, hover and overlays |
| `gui/ComponentModelRegistry.cpp` | 239 | Domain-specific component model mappings |
| `gui/GuiZipArchive.cpp` | 339 | Project and plot archive reading/writing |
| `gui/GuiOutputRetention.cpp` | 78 | Result output retention policy |

The focused diagram is in [AS-IS](as-is.md); the proposed structure is in [TO-BE](to-be.md).

## Case round-trip verifier boundary (2026-12-05)

The integrated IEEE9/generic-case layout, editing, simulation-gate, and
save/reopen workflow now lives in `GuiCaseFileRoundTripVerifier` instead of
`main.cpp`. Its fixture follows the IEEE9 built-in transformer API and verifies
the added transformer's endpoints and edited electrical parameters after
reload. The macOS Release GUI target builds and the focused
`dpsim-gui-case-file-roundtrip` CTest passes. Linux and Windows validation
remain pending; the installed app bundle was not refreshed.

## Architecture findings

### Coupling and responsibility concentration

- `GuiController` combines QML-facing commands with document state, edit/undo history, recovery, project serialization, CIM/C++ import/export, plot archive operations, result export, settings, layout coordination, and simulation orchestration. Changes to these paths can affect several unrelated workflows.
- Simulation orchestration and completion now have separate translation units: `GuiControllerSimulation.cpp` prepares and launches work, while `GuiControllerSimulationCompletion.cpp` owns stale-result checks, validation history, result publication, and contextual failure reporting. The controller remains the QML facade and owns the state transitions.
- The pre-controller CLI command group now dispatches through `GuiPreControllerCommandDispatcher`; simulation, model-policy, and project verification stay grouped in `GuiSimulationCommandDispatcher`. The integrated imported CIM PF/DP/EMT workflow lives in `CimSimulationVerifier`; built-in CIM layout-cache export and verification dispatch through `GuiCimLayoutCacheCommand`; SVG asset verification lives in `GuiSymbolAssetsVerifier`; and the native EMT canvas diagnostic lives in `InProcessEmtCanvasVerifier`. `main.cpp` owns startup sequencing and the post-controller GUI entry points.
- The DP/EMT three-phase SSN smoke scenario and its numerical parity checks now live in `DpsimPh3SsnSmokeCommand`; `main.cpp` retains the established CLI name and delegates to that command. Its existing CTest passes after extraction.
- `Main.qml` combines presentation with a substantial amount of network interpretation: canvas hit testing, connection previews, rotation/orientation/anchor logic, component editing, event/settings panels, project dialogs, and plot workspace serialization. Source-specific bus and component projection now live in `CanvasModel.js`; component search, selection, and large-network hit testing live in `CanvasSelectionState.qml`, which also drops selections whose model objects were removed. Transient run-button busy-state gating lives in `NetworkRunEligibility.qml`; source-specific topology readiness lives in the shared C++ `GuiNetworkRunPolicy`, while simulation preflight remains authoritative before launch.
- `main.cpp` now delegates pre-controller commands and QML-verification workflows to dispatch modules. It remains the composition point for platform startup, single-instance lifetime, controller construction, and engine startup; post-controller canvas-settings and benchmark-layout entry points remain explicit there.
- `DpsimCanvasNetworkAdapter` uses one load-spec builder for PF/DP and in-process EMT translations, so both emit load power in the kW/kvar schema consumed by `DpsimNetworkCaseSpec`. This fixes a silent fallback to default EMT-canvas load values; the focused canvas run verifies configured and event-updated load power and converged PF initialization.
- Orthogonal blocked-cell encoding and Manhattan/A* path search now live in `DpsimTopologyRouter`; `DpsimTopologyInputBuilder` creates the shared topology snapshot; `DpsimTopologyGridLayout` prepares electrical symbols and obstacles and selects route candidates. The route behavior and stress checks are unchanged in the macOS layout-persistence, layout/zoom-stress, and C++ import-path workflows (3/3).
- Biconnected bus-block analysis and meshed-core force refinement now live in `DpsimTopologyMeshedCoreLayout`. The grid-layout algorithm passes its adjacency/core/edge snapshot and applies the returned coordinates; layout persistence and IEEE118 stress pass (2/2).
- Graphviz graph construction, the `neato` invocation, and coordinate extraction now live in `DpsimTopologyGraphvizLayout`. `DpsimTopologyGridLayout` passes bus IDs and plain component connection descriptors; optional Graphviz compile/link conditions remain in CMake. The macOS build and layout-persistence, layout/zoom-stress, and C++ import-path workflows pass (3/3).
- `DpsimNetworkRunner.cpp` is the shared orchestration boundary: it parses the case, computes PF initialization, dispatches DP/EMT model assembly, and applies common CSV/result projection. `DpsimNetworkDpRunner` and `DpsimNetworkEmtRunner` own domain-specific model construction, event wiring, and execution. Both return the output CSV path so their plot, frequency, cancellation, and raw-data result fields use one projection without collapsing electrical differences.
- `DpsimEmt3CaseValidator` owns Canvas EMT configuration, component identity, source classification, and collection assembly. `DpsimEmt3BranchValidator` owns electrical branch checks and connectivity graph construction; `DpsimEmt3PassiveLoadValidator` owns shunt, passive, load, and current-source checks; `DpsimEmt3GeneratorValidator` and `DpsimEmt3InverterValidator` own generator/inverter capability and parameter checks. `DpsimEmt3TopologyValidator` owns slack selection, bus nominal-voltage propagation, transformer/branch voltage compatibility, PCC feasibility, and reachability. All validators operate on the shared typed case network; `DpsimEmt3CaseGenerator.cpp` owns generated-source orchestration and result mapping. Blank Canvas to PF/DP network conversion and supported in-process EMT translation have moved into `DpsimCanvasNetworkAdapter`. PF, component, and runtime emitters consume the same typed network model; collision-safe generated-name normalization has its own helper.
- `DpsimTopologyLayout` exposes the topology import/layout API, `DpsimTopologyInputBuilder` maps configuration into a typed snapshot, and `DpsimTopologyGridLayout` owns grid placement and routing preparation. Both are separate from the QML canvas, but `Main.qml` also owns rendering geometry and interaction geometry. A renderer type called `SystemTopologyRenderer` is not present under `gui/` at this commit; the visible renderer is QML plus `SvgSymbolImageProvider`.

### State ownership and communication

- The controller's `m_model.configuration` is the canonical mutable network/simulation `QVariantMap`; `GuiModelSessionState` groups it with source/template identity and solver mode. QML reads it through `configuration` and edits it through controller invokables.
- QML keeps transient selection, panel, viewport, drag/wire preview, and much plot workspace interaction state. The workspace snapshot is sent to/from the controller for persistence. This is a practical UI/model split, but the boundary is large and should be documented and tested.
- Controller state for preferences, document recovery, results, run progress, and errors lives in separate members, with settings in `QSettings`, `.sim`/recovery JSON and ZIP data on disk, result CSV/log files, and plot-run archives. Undo snapshots and project fingerprints create additional lifecycle invariants.
- QML/C++ communication is concentrated through one context property, `guiController`, many properties/invokables, and change signals. This is understandable but makes the controller a broad facade and can trigger broad configuration notifications.

### Performance and lifecycle risks to measure

- Large canvases combine QML model traversals, component/port geometry, canvas drawing, and click hit testing. The large-network path explicitly loops over component and bus ports. Measure at IEEE9/39/118 before changing redraw or caching behavior.
- The 2026-12-04 Release stress run added phase-level timing inside the large-network Canvas: IEEE118 connection construction/drawing peaked at 167 ms of a 178 ms Canvas paint, with 525 rendered connections, 372 stored routes, and 2,438 route points. Component and bus drawing phases peaked at 9 ms and 2 ms. Routed connections now take endpoints directly from their stored route instead of first calculating offsets that are immediately overwritten. A same-host comparison was 181 ms before and 178 ms after; this single-run difference is not a controlled performance result. A profiling-only, loopback Qt Profiler endpoint now supports repeatable QML traces. With the profiler attached, the same IEEE118 stress workflow measured 11,175 ms before metadata caching, 7,856 ms after template lookup caching, and 4,656 ms after bounded component-artwork caching. Maximum Canvas paint fell from 296 ms to 153 ms to 90 ms. Profiler instrumentation adds overhead, so these captures are a controlled relative comparison, not production timings. The visible-session freeze reproduction and thread backtrace remain outstanding.
- `Main.qml` lazily indexes the controller's constant template list by ID and memoizes derived component artwork names in a bounded 2,048-entry cache. The existing mapping rules are unchanged; cache keys include kind, title, and symbol hint. Focused Release checks for benchmark switching, large-network interaction, and symbol assets pass after the change. The profiler build switch defaults off and is documented in `gui/README.md`. The stress workflow also passed on the active XCB desktop display: IEEE118 completed in 2,157 ms with a 231 ms maximum heartbeat gap and 30 ms maximum Canvas paint; the 16-request burst retained one concurrent layout worker. The reported system wait/force-quit prompt did not appear, so the freeze remains unreproduced.
- `DpsimNetworkRunner` assembles an internal PF model before DP/EMT runs, then dynamic model objects and CSV/result representations. Time PF initialization, solver execution, file output, CSV parsing, and result construction separately.
- `ResultPlot.qml` builds display caches and repaints on several property signals. Measure data load, cache rebuild, and paint at realistic signal/sample counts before optimizing.
- `GuiController` dispatches simulations and C++ topology previews through QtConcurrent, with cancellation/progress handling. The timed `QProcess` build/run loops for generated EMT and standalone C++ examples are isolated in `DpsimExternalSimulationRunner`; desktop call sites remain off the GUI thread, while CLI verifiers may call synchronously. This keeps process control on portable Qt APIs and gives future platform-specific process needs one boundary.
- Run identity, cancellation, temporary files, output retention, recovery, and asynchronous snapshot loading need repeat-run and close/reopen coverage. No lifetime or cleanup change should precede such checks.

### Duplicated logic and maintainability concerns

- Unit scaling and conversion are represented in `EngineeringUnits.js`, controller/network translation code, and simulation builders. Consolidate only conversion rules proven equivalent and protect their numeric semantics.
- Component identity/model mapping is split among palette metadata, `ComponentModelRegistry`, canvas translation/generation, and the runner's model construction. A single audited map should describe supported kinds per domain without collapsing distinct PF/DP/EMT behavior.
- Endpoint side selection and hit-testing remain QML-owned. Rotation normalization, terminal-side rotation, component terminal offsets, and busbar tap offsets use the shared `ComponentGeometry` rules in C++ and QML. Topology layout uses the same component and busbar anchor distances as the QML canvas; keep endpoint selection and rendering tests aligned with those shared offsets.
- Quarter-turn normalization, port-side rotation, component terminal axis, and busbar axis are shared through `ComponentGeometry` between QML-facing controller calls and `DpsimTopologyLayout`. The symbol and layout regression group passes for 0/90/180/270-degree behavior. The Linux interaction verifier now rotates a GFL, drags it through the canvas preview/commit path, checks movement undo/redo, and connects its rotated terminal with connection undo/redo; this passes under both offscreen Qt and the active XCB desktop. Interactive anchor review at representative zoom levels on macOS remains open.
- Import/export and project persistence are currently controller methods. C++ and CIM/CGMES roundtrips and `.sim` compatibility require fixtures before moving implementations.

## Regression and performance baseline

The repository already has a broad GUI verifier list in `gui/CMakeLists.txt`, including project persistence, case roundtrip, C++ import/export, CIM import, component drop, canvas settings, logging, plot workspace/render cache, sequential runs, network benchmarks, and IEEE9/39/118 cases. `main.cpp` includes these verification handlers.

The host initially lacked Qt Svg development metadata. System package installation was unavailable, so the matching Fedora development RPM was downloaded and unpacked under the ignored build directory; no system packages were changed. With that local CMake package path, `dpsim-gui` and `dpsim-gui-zip-archive-tests` built successfully using GCC 16, Qt 6.11.2, and a Release configuration. This also exposed five `-Werror=range-loop-construct` failures in controller-state logging; changing the loop variables to explicit `std::string` values made the existing Linux build compile without changing logged names or simulation calculations.

The installed component passed `gui/VerifyGuiInstall.cmake`, including executable/data/license presence, desktop entry and icon references, runtime library resolution, and absence of build-tree library paths. The installed executable passed `--verify-theme-consistency` and an IEEE9 PF run. `--verify-built-in-logging` passed for IEEE39 and IEEE118 EMT; `--verify-csv-result-sampling` kept the expected 1,000 display points from 100,000 samples.

Initial focused CTest run: 5 of 11 passed (`zip-archive`, `component-drop`, `layout-persistence`, `theme-consistency`, and `cpp-import-export`). The first Linux continuation fixed two verifier/setup gaps while also correcting a real canvas collision: the case roundtrip now selects its IEEE9 fixture before layout, selecting `slack-piline-load` restores its built-in editable network, and shared layout geometry reserves the fixed canvas-card footprint as well as IEC artwork. The case-roundtrip and project-persistence checks now pass.

The three imported EMT initialization checks now pass. Their verifier requires phase-resolved current traces, while the normal GUI preference can disable that logging. The verifier now enables the needed channels only for its run and restores the original settings on every exit path. Linux CTest runs also receive per-test `XDG_CONFIG_HOME` directories, avoiding both changes to desktop preferences and concurrent settings races. The imported EMT checks pass for IEEE9/39/118 (3/3).

Additional Linux verification: after the initial 5-of-11 baseline, the focused parity group covering canvas settings, CIM import, component drop, EMT canvas UI, IEEE118 open, layout persistence, network validation, undo/redo, large-network interaction, themes, and C++ import/export is green. The EMT canvas UI verifier had retained a parameter-overview window pointer across `.sim` reload, which intentionally closes auxiliary windows, and later selected the stale hidden window after reopening. It now reopens the overview, selects the visible window, and reacquires the active editor after QML updates. `emt3-canvas-ui` passed three consecutive runs, and the nine directly related UI/persistence checks all passed together. The network benchmark verifier also passes after its EMT expectation was aligned with the runner's `Voltage RMS · pu · Node 2` label for a bus whose ID has no trailing number; its DP/EMT transformer-resistance response assertions remain intact. `sequential-runs` now passes after its IEEE9 progress fixtures explicitly select the IEEE9 template before running DP and EMT.

The plot-workspace verifier exposed a shared QML indexing error: tile selectors index PF-init/main plot assets, while run retention had checked them against the shorter run list. Remapping now validates against the asset list, and the verifier resolves selected assets to their owning runs when checking asynchronous archive loading. `plot-workspace` passes on Linux, including selection retention and archive loading across three runs.

Benchmark switching previously failed because 320-unit minimum branch spacing left IEEE118 without a clear route for `line1` at `bus2`; restoring the 400-unit span resolves routing while keeping positions, routes, and collision checks valid. Its symbol-axis verifier also called the four-argument QML `componentPortOffset` method with only three meta-object arguments, yielding a false zero offset. It now supplies the terminal side explicitly. The benchmark-switching and nine related layout/import checks pass, and the installed Linux application passes both benchmark switching and save/reopen layout verification.

The symbol verifier initially inspected IEEE39 at the overview zoom, where QML intentionally leaves off-viewport SVG loaders inactive below a scale of 0.08. The verifier now zooms into the visible viewport before checking instantiated images, preserving the existing minimum image count, tint, load-status, and oriented-asset assertions. The focused symbol check passes under the offscreen QPA plugin.

The saved Linux capture confirms the symbols render and tint correctly, but labels are crowded at the 9% scale needed to activate the overview tiles. The asset verifier is not a label-legibility check; review label visibility and density separately at representative overview and working zoom levels before claiming visual parity.

Full Linux CTest run on the Release build after these fixes: 51/51 passed. The network benchmark, C++ import/export, benchmark switching, related layout checks, symbol assets, and all imported CIM EMT/DP initialization checks passed. After adding the repeated layout/zoom/pan stress test, the complete suite passed 52/52 in 207.91 seconds; the network benchmark verifier took 174.60 seconds and the new stress verifier took 10.18 seconds. Two C++ parity verifiers cover source-only read-only import/exact export roundtrip and import of the bundled nine-bus C++ example with a responsive canvas. The latter distinguishes the standard canvas from the large-network tiled canvas. Busbar anchor geometry, PQ/PV/VD roles and rotated generator ports, and logging preferences are also registered with CTest. The complete Release suite passed 58/58 in 209.65 seconds after the integrated workflow was expanded and extracted; network benchmarks took 171.14 seconds and layout/zoom stress took 10.90 seconds. A rebuild and focused stress rerun passed afterward.

After that full run, commit `fb19c99a` changed `GuiController::autoLayoutAsync` to run a single layout worker at a time and retain only the newest changed request while a worker finishes. The IEEE118 stress verifier now issues 16 changed-input requests and asserts the final layout is applied and peak concurrent workers is one. The Release build and focused `dpsim-gui-layout-zoom-stress` check passed after the change (12.91 s in the latest run). This measures worker concurrency and GUI responsiveness; it does not claim an IEEE118 solver-performance improvement.

The platform CI job checks Linux QML startup with the passing theme verifier and tests the installed Linux IEEE9 PF path. Its Linux job also runs the focused parity regression group for C++ import/export and read-only examples, `.sim` and project persistence, canvas drop/rotation/connection interactions, IEEE9/39/118 layout stress, PF roles, logging, plotting, sequential runs, EMT canvas editing, and CIM imports. The symbol verifier now enters the tiled detail view before inspecting live QML image instances, so headless CI covers active SVG loading as well as tint and orientation URLs.

## Stability and cross-platform requirements added to the work plan

The handover reports a Linux freeze involving repeated auto-layout and zoom, including Qt's “Wait or Force Quit” prompt. The report has not been reproduced in the automated Linux run. The `layout-zoom-stress` verifier loads IEEE9-PF/39/118, issues 20 layout requests per case while alternating zoom and pan, measures request, zoom, pan, canvas-paint, and event-pump durations, records GUI heartbeat gaps and layout state transitions, and checks the resulting bus/position state. On Linux it now also records process user/system CPU time and current/peak resident memory from `/proc/self/status` and `getrusage`; other platforms report these OS metrics as unavailable. Its integrated IEEE39 workflow also edits a load, selects PF/DP/EMT modes, runs twice in EMT, checks plot data, archives both plot snapshots, and saves/reopens the `.sim` project and workspace. The test-only workflow was extracted from `main.cpp` into `LayoutZoomStressVerifier.cpp` to reduce entrypoint/test-harness coupling. The component-drop CLI verifier has now been extracted to `ComponentDropVerifier.cpp`; `--verify-component-drop` and its checks are unchanged. Its CTest passed ten consecutive offscreen runs and it passed with XCB after extraction.

The stress verifier now activates the actual QML Auto layout, zoom-out, and
zoom-in buttons with mouse input. For each IEEE9/39/118 fixture it sends a burst
of 20 Auto layout attempts interleaved with 20 zoom-out/in pairs, then retries
after the layout settles. It checks click signals, zoom direction, layout state
transitions, and that each burst uses one worker. The full Release CTest suite
passed 59/59 in 310.77 seconds; the stress test passed five consecutive
offscreen reruns in 62.79 seconds. On the active XCB desktop, button
clicks/attempts were 19/21, 17/21, and 12/21; maximum button-input latency was
67, 21, and 140 ms, and maximum GUI heartbeat gaps were 72, 87, and 169 ms.
IEEE118 remains above the 50 ms responsiveness target. The changed-input burst
also retained one concurrent worker. These visible-session runs did not
reproduce the reported wait/force-quit dialog; an actual-freeze thread
backtrace remains open.

Before optimization, one local stress run measured layout/request-batch/maximum-combined-iteration/GUI-heartbeat-gap as 903/763/103/120 ms (IEEE9), 2,801/2,563/173/197 ms (IEEE39), and 13,455/12,646/823/952 ms (IEEE118). The layout requests returned in 0 ms; the largest delays were in viewport updates and event processing, which pointed to GUI-side work rather than synchronous layout invocation. After adding a cached bus-id lookup for repeated edge rendering and debouncing workspace-state persistence during zoom/pan, one run measured 738/608/92/109 ms, 1,669/1,485/124/140 ms, and 7,253/6,705/508/514 ms, respectively. The 2026-12-03 offscreen capture measured 737/603/94/113 ms (IEEE9), 1,623/1,442/119/140 ms (IEEE39), and 7,259/6,718/519/519 ms (IEEE118) for layout/request-batch/maximum-combined-iteration/heartbeat-gap. Peak QML Canvas paint was 172 ms on IEEE118; zoom invocation peaked at 161 ms and event pumping at 396 ms. Process CPU user/system deltas were 773/114 ms, 1,648/22 ms, and 8,102/88 ms; RSS went 117,444→218,744 KiB, 218,744→144,556 KiB, and 144,556→168,660 KiB, with 219,324 KiB process peak RSS. This is one same-host capture, not a controlled benchmark or leak test; allocator behavior and offscreen rendering affect the figures. UI/event-pump delays remain above the aspirational 50 ms interaction target on IEEE118. A thread backtrace from an actual freeze and a visible desktop reproduction remain open. No DPsim Core numerical algorithm was changed.

Keep the single Qt/C++ codebase portable to future Windows builds; isolate native packaging and OS API differences. Native installers and a parameter-expression workspace are future roadmap items only and must not delay parity, stability, or the current refactoring work.

### Initial performance measurements

Host: Fedora 45, Release build, current source at `e34f0acbe`, local Qt 6.11.2. CLI timings are total process wall time (startup + network setup + simulation + result conversion + teardown), not isolated DPsim Core solver time. Each case was run once; treat these as a coarse baseline only.

| Path | Case | Wall time |
|---|---|---:|
| QML startup/theme verification | Installed GUI | 0.87–0.93 s (5 runs; median 0.88 s) |
| PF | IEEE9 | 0.19 s |
| PF | IEEE39 | 0.15 s |
| PF | IEEE118 | 0.15 s |
| DP | IEEE39 | 0.16 s |
| DP | IEEE118 | 0.15 s |
| EMT | IEEE39 | 0.18 s |
| EMT | IEEE118 | 0.19 s |

`ieee9-pf` exposes PF only; its DP/EMT CLI attempts are rejected and excluded. These sub-second process figures are dominated by application startup, so a meaningful before/after simulation comparison still needs phase-level timers or repeated warmed runs. Canvas latency, import time, memory, and isolated solver time are not measured yet. The existing `--verify-network-benchmarks` path checks behavior and is not itself a timing benchmark.

## Prioritized implementation plan

| Priority | Isolated work | Benefit | Main risk | Required checks |
|---|---|---|---|---|
| 0 | Make Linux Qt dependencies and CI install/startup path complete | Reproducible Linux build and packaging parity | CI package/runtime differences | Fedora Qt Svg requirement documented/scripted; local configure/build/install and IEEE9 PF pass; Linux CI job added |
| 1 | Record current verifier and timing baseline | Prevents refactoring without evidence | Existing flaky or costly cases | Full CTest result; focused C++/CIM/`.sim` roundtrips; repeated PF/DP/EMT runs; timings and fixture revision |
| 2 | Reproduce and profile the reported Linux auto-layout/zoom freeze in a visible desktop session; extend stress coverage to resource and repeated-action telemetry | Establishes whether and where the GUI event loop stalls | Headless tests may not reproduce window-manager behavior; timing assertions can be flaky | Automated coverage now includes 20 layout requests, zoom/pan, edits, PF/DP/EMT mode selection, consecutive runs, plots, save/reopen, and Linux CPU/RSS telemetry. Still capture a thread backtrace on an actual freeze and reproduce it in a visible session |
| 3 | Continue extracting verification cases out of `main.cpp` while retaining CLI names | Smaller entrypoint and test ownership | Test harness behavior and CMake registration | `LayoutZoomStressVerifier`, `ComponentDropVerifier`, `ComponentPortConnectionVerifier`, `UndoRedoVerifier`, `CimImportVerifier`, and `CppImportPathVerifier` are separate modules; the CIM import/export workflow passes its fixture plus IEEE9/39/118 profile checks on macOS (4/4), and C++ rendering/auto-layout/rotation/persistence/zoom checks pass on the imported IEEE9 source. The larger QML interaction verifiers pass focused coverage, with port connection repeated 10 times offscreen and under XCB; continue one cohesive group at a time |
| 4 | Centralize shared canvas orientation/anchor/port calculations | One rule set for previews, rendering, hit tests, and connections on Linux/macOS | Visual or connection regressions | Shared rotation/side/axis and component/busbar anchor offsets are in `ComponentGeometry`; Linux role/rotation, rotated drag/preview/commit, connection undo/redo, and benchmark checks pass, including the active XCB backend. Cross-platform visual review on macOS at representative zoom levels remains open. |
| 5 | Consolidate validated component/domain mappings and shared unit/signal metadata | Less duplicated mapping logic | Incorrectly merging domain-specific models | Registry coverage plus PF/DP/EMT numerical comparisons and import/export roundtrips |
| 6 | Separate cohesive project/interchange persistence operations from controller | Easier review and stable `.sim`, C++, CIM/CGMES behavior | Schema/identity drift and atomic-write behavior | Versioned `.sim` roundtrip, recovery, C++ roundtrip, CIM import/export, corrupt-file handling |
| 7 | Profile and tune runner/result/plot paths | Measured responsiveness and memory improvements | Numerical changes, output/memory drift | IEEE9/39/118 before/after timings; solver output tolerance comparison; plot cache and sequential-run checks |
| 8 | Reduce controller/QML state coupling where evidence shows duplicated ownership | Clearer state source and fewer broad updates | User interaction behavior and persistence | Canvas, settings, event, logging, themes, plot workspace, undo/redo, save/reopen interaction tests |

Each row is a separate change and commit. Do not alter DPsim Core algorithms. Keep all import/export formats, `.sim` compatibility, simulation modes, logging, events, themes, plotting, and examples available.

## Current Linux parity assessment

## Network-source functionality coverage (2026-12-04)

This matrix tracks shared GUI behavior by network source. “Covered” means the
named regression exercises the behavior for that source; a shared controller
or widget alone does not count as a source-specific test. C++ examples remain
restricted to operations their authored executable and imported topology can
safely support.

| Capability | Built-in networks | Imported CIM networks | Imported C++ examples | Blank Canvas |
|---|---|---|---|---|
| Open/create and render topology | Covered by `benchmark-switching`, `ieee118-open`, and `network-benchmarks` | Bundled IEEE9/39/118 canvas import and render checks pass in `cim-canvas-ieee9/39/118` | Read-only topology and source roundtrip are covered by `cpp-readonly-import` and `cpp-import-export`; the loaded IEEE9 example is checked by `cpp-import-path` | Covered by `emt3-canvas-ui`, `component-drop`, and `component-port-connection` |
| Select, inspect, and edit supported properties | Covered by `power-flow-roles`, `benchmark-switching`, and `network-benchmarks` | Canvas parameter overview and imported equipment details are covered by `cim-canvas` and `cim-parameter-overview-ieee118`; grid-source voltage/resistance, load/generator P/Q, line R/L/C/G, transformer parameters, and shunt conductance/susceptance edits reach the shared case parser; coverage of the full CIM equipment/profile surface remains partial | Imported topology and parameters are intentionally read-only because the authored executable cannot accept arbitrary GUI edits; the property panel exposes values as non-editable and says the run uses the authored model | Covered for component placement, parameter/settings editing, and event paths by `emt3-canvas-ui`, `canvas-settings`, and `large-network-interactions` |
| Simulation configuration and PF/DP/EMT behavior | Covered for supported template/domain combinations by `network-benchmarks` and `sequential-runs`; unsupported combinations remain explicitly rejected | Bundled imported cases have PF/DP/EMT checks in `cim-import-ieee9/39/118` and `cim-dp-pf-initialization-ieee9/39/118`, `cim-emt-pf-initialization-ieee9/39/118`; profile/domain limitations are reported by import validation | Authored execution is supported; the GUI does not claim to reconstruct or switch the domain of arbitrary C++ source. Per-example domain coverage remains partial | Covered for supported registry-backed components and events by `network-benchmarks`, `emt3-canvas-ui`, `sequential-runs`, and the SSN regressions |
| Save/reopen, results, and plotting | Project, layout, and plot persistence are covered by `project-persistence`, `layout-persistence`, and `plot-workspace`; built-in-specific plot-run switching coverage remains partial | CIM canvas verifier saves and reloads a rotated imported project; result reload/plot coverage across every profile remains partial | `cpp-layout-plots` runs an authored C++ PF example, checks signal axes, then saves/reopens the `.sim` with sampled plots and embedded full-resolution CSV; per-example/domain coverage remains partial | Covered by integrated save/reopen, repeated-run, and plot checks in `layout-zoom-stress`, `project-persistence`, and `plot-workspace` |
| Auto-layout, zoom, and canvas interaction | Covered for built-in switching and large networks by `layout-zoom-stress` and `large-network-interactions`; the latter checks middle-button pan on IEEE39 | `large-network-interactions` exercises component drag, middle-button pan, and zoom on imported IEEE118 CIM; import checks also cover auto-layout and fit-to-view | `cpp-import-path` moves an imported block, triggers shared Auto Layout, verifies routes/canvas dimensions, and checks middle-button pan and zoom | `component-drop` checks middle-button pan on the Blank Canvas starter; zoom, auto-layout, and interaction are also covered by `layout-zoom-stress`, `component-port-connection`, and `large-network-interactions` |
| Rotate 90° and preserve project state | `project-persistence` covers IEEE9, slack/PiLine/load, IEEE39, and IEEE118; `benchmark-switching` exercises the shared GUI rotate command | `cim-canvas-ieee9/39/118` selects equipment, invokes the shared QML rotate action, checks electrical-state preservation, and round-trips `.sim` | `cpp-import-path` exercises QML selection/rotation and `.sim` save/load for an imported example | `component-drop` exercises the shared QML rotate command; `project-persistence` covers Blank Canvas `.sim` save/load |

Cross-cutting logging, themes, and result sampling have separate checks
(`logging-settings`, `theme-consistency`, and `csv-result-sampling`). This
matrix is a current coverage record, not a parity-complete claim. Linux has
the broadest integrated platform validation; the latest macOS changes have
focused Release checks. Windows builds and the explicitly partial/pending
source-specific behaviors above remain pending.

- The same Qt/C++ GUI target and QML module are used across platforms. CMake has macOS-specific bundle deployment, Windows deployment, and Linux desktop file/icon installation; Linux expects system Qt libraries.
- The Fedora developer dependency script omitted all Qt GUI development packages, and the documented Fedora install command omitted Qt Svg. Both now include `qt6-qtsvg-devel`.
- The platform smoke workflow previously tested Windows and macOS only. It now includes Linux and checks the installed executable, resolved runtime libraries, launcher/icon, QML startup, and an installed IEEE9 PF run. Its Linux job also launches the installed `.desktop` entry with `gio launch`, verifies the packaged process survives startup, and terminates the test process.
- Local Linux build and installed-app checks passed after supplying the missing Qt Svg development metadata locally. The installed package passes launcher/icon/runtime-library checks, theme verification, IEEE9 CIM EMT initialization, IEEE9 PF execution, and the read-only C++ import check. Case-file roundtrip, C++ import/reimport, project persistence, EMT canvas UI, network benchmarks, benchmark switching, sequential runs, plot-workspace, active SVG loading, logging preferences, role selection, rotated generator ports, busbar anchors, the extracted layout stress verifier, and the broader checks listed above pass. An earlier full suite passed 59/59 in 385.55 seconds; after the metadata caches and shared anchor offsets, full runs passed 59/59 in 302.30 and 303.36 seconds.
- After the QML metadata caches, the full Linux Release CTest suite passed 59/59 in 302.30 seconds. A refreshed isolated `DPsimGUI` install passed `VerifyGuiInstall.cmake`, theme startup, and the installed IEEE9 PF run. Launching the installed desktop entry through `gtk-launch` started the installed binary and kept it alive for a four-second smoke check. The suite remains serial; its network-benchmarks test accounted for 157.18 seconds of this run.
- After sharing component and busbar anchor offsets, all 59 Linux Release CTests passed in 303.36 seconds. The refreshed package passed `VerifyGuiInstall.cmake`, power-flow role/rotation verification, benchmark switching, and installed IEEE9 PF. The registered desktop entry started the installed executable and remained open during a four-second startup check.
- Three post-anchor-refactor XCB desktop stress captures measured IEEE118 layout at 2,162/2,171/2,175 ms, request/zoom/pan at 1,963/1,954/1,974 ms, maximum Canvas paint at 32/30/30 ms, and heartbeat gap at 223/229/223 ms. Medians were 2,171/1,963/30/223 ms, compared with one pre-refactor XCB capture of 2,157/1,959/30/231 ms. This same-host sample shows no clear responsiveness regression; it is not a controlled benchmark and did not reproduce the system wait/force-quit dialog.
- The component port-to-bus interaction verifier had a test-harness coordinate error: it supplied content-item coordinates to `QWindow` mouse input, and its large-canvas setup omitted the optional forced-side argument when invoking `componentPortOffset`. It now maps live item centers through the Qt Quick scene, waits for the test window to activate, sizes the test canvas to fit the target, and supplies the same terminal side used by QML. Large-canvas hit testing now chooses the nearest eligible component or bus port instead of the first matching port, avoiding wrong-endpoint selection when the overview zoom makes several ports fall within the hit radius. The verifier moves its test endpoints into a reserved IEEE39 canvas corner and is registered with CTest. It passes 10 consecutive offscreen runs; local XCB verification is also included in the targeted Linux check. The component-drop verifier also passes 10 consecutive offscreen runs and XCB, covering component search, palette drag preview, placement, paste, and bus drag preview/commit. The refreshed isolated GUI install passes package/runtime dependency checks and the connection, component-drop, and theme verifiers, plus an installed IEEE9 PF run. The full build-tree suite passes 59/59 in 385.55 seconds. The automated stress suite continues to cover edits, mode changes, consecutive runs, plots, and save/reopen in an integrated IEEE39 workflow.

## QML classification profile follow-up (2026-12-04)

The large-network stress trace showed repeated calls to `isGenericCxxExample`
and `largeNetworkView` across overview delegates. `Main.qml` now exposes their
derived values as readonly QML properties, preserving the existing helper
methods while letting QML cache the result against its property dependencies.
In comparable profiler captures, inclusive time for
`isGenericCxxExample` decreased from 1.408 s across 94,717 calls to 0.054 s
across 32,916 calls; `largeNetworkView` decreased from 1.521 s across 59,610
calls to 0.076 s across 57,697 calls. The cached large-network expression ran
23 times. The profiler adds substantial runtime overhead, so these numbers
describe the targeted QML work and do not establish end-to-end responsiveness.

After disabling the profiling-only endpoint, the Release build succeeded and
the full Linux suite passed 59/59 in 184.51 seconds with two CTest jobs. The
active XCB stress verifier also passed IEEE9/39/118, including the repeated
layout/zoom controls, changed-input coalescing, and the IEEE39 save/reopen and
repeated-EMT workflow. In this single post-change XCB capture, IEEE118 layout
took 5,211 ms, the request/zoom/pan batch 879 ms, the maximum heartbeat gap
120 ms, and the maximum zoom-button latency 134 ms. Compared with prior desktop
captures, layout duration varied substantially; no overall speedup is
claimed. The 50 ms interaction target is still exceeded, and a visible freeze
with a thread backtrace remains an open investigation.

## Zoom and auto-fit cancellation follow-up (2026-12-04)

The next profiler trace showed that a scale change could trigger content-size
handlers while initial-fit mode was still active. Those handlers recentered and
synchronously persisted the workspace before `zoomCanvas` restored the
viewport anchor. A separate queued fit from a finishing layout could also run
after a manual zoom and replace the user's view. Manual zoom and Flickable
movement now cancel fit mode, stop the pending fit timer, and invalidate
queued layout-fit callbacks with a view-interaction generation. The stress
verifier checks that the viewport center remains on the same canvas point
after zoom. It passed five consecutive offscreen runs and the active XCB
workflow.

In comparable profiler captures, `centerFittedCanvasViewport` dropped from
1.587 s over 178 calls to 0.001 s over 390 calls, and synchronous
`persistProjectWorkspaceState` from 1.298 s over 141 calls to 0.042 s over 7
calls. `zoomCanvas` fell from 5.747 s / 145.6 ms maximum to 5.475 s / 91.5 ms
maximum across 186 calls. These instrumented figures show less redundant
recenter/persistence work but do not prove an overall UI speedup. With the
profiling endpoint disabled, the full Linux Release CTest suite passed 59/59
in 180.10 seconds. An XCB stress run passed with IEEE118 at 4,553 ms layout,
1,312 ms request/zoom/pan batch, 141 ms maximum heartbeat gap, and 94 ms
maximum zoom-button latency. The 50 ms interaction target and visible freeze
reproduction remain open.

After the source change, the `DPsimGUI` component from `251d285d8` was
installed into a fresh isolated Linux prefix. `VerifyGuiInstall.cmake` passed
with the launcher/icon, required data and license files, resolved runtime
libraries, and no build-tree library dependency. The installed binary passed
theme verification, IEEE9 PF, and the complete IEEE9/39/118 layout/zoom stress
workflow. Its registered desktop entry launched through `gio` and remained
alive for the three-second startup check; the test process was then cleaned
up. The checked build has QML profiling disabled.

## Current-source XCB stress baseline (2026-12-04)

After discarding a viewport-culling experiment that did not establish a
repeatable gain, the standard profiling-off Release build was rebuilt from the
clean source tree and the visible XCB stress workflow was rerun. The full
IEEE9/39/118 layout/zoom/pan stress and its IEEE39 edit, PF/DP/EMT mode,
consecutive-run, plot, and save/reopen workflow passed. For IEEE118, layout
took 4,428 ms; the repeated request/zoom/pan batch took 1,322 ms; maximum
Canvas paint was 20 ms, including 17 ms in connection preparation/drawing;
maximum GUI heartbeat gap was 133 ms and zoom-button latency was 102 ms. The
16-request changed-input burst retained one concurrent layout worker and
completed in 2,077 ms. Process peak RSS was 339,948 KiB. This is one unprofiled
desktop run, not a controlled comparison; it confirms current behavior and
provides a fresh baseline without claiming that the discarded experiment
improved it. The 50 ms interaction target and visible freeze reproduction
remain open.

## C++ example paths and GUI install component (2026-12-04)

The C++ source/build path rules have moved from `GuiController.cpp` into
`GuiPaths`, alongside the existing installed-data lookup. Search order and
macOS bundle/Linux prefix locations are unchanged. The GUI install component
now includes the generated C++ example manifest, registered sources, and
example executables when `DPSIM_BUILD_EXAMPLES` is enabled. `VerifyGuiInstall`
requires the manifest and, when given a build root with examples enabled,
checks that every listed source and executable is present. The Linux workflow
passes its build root so the same check runs in CI.

The Release GUI rebuilt successfully, and the five C++ import/export, read-only
import, source-path, `.sim`, and project-persistence regressions passed. The
install verifier passed a lightweight symlink fixture containing all 139
manifest sources and executables. An examples-enabled `DPsimGUI` component
installed into a fresh `/home` prefix and passed `VerifyGuiInstall.cmake`,
including dependency checks and all 139 source/executable entries. Its installed
theme check, IEEE9 PF run, and packaged standalone C++ PF example also passed.
The first staging attempt under `/tmp` exceeded that filesystem's quota; its
partial install was removed before rerunning on `/home`. The Linux CI job uses
`DPSIM_BUILD_EXAMPLES=OFF` to avoid building/installing the large executable
set, so its empty-manifest path still awaits a remote CI run.

## Linux CI parity regression expansion (2026-12-04)

The Linux platform workflow previously ran only the common CIM-import,
IEEE118-open, and theme verifiers before its installed-app checks. It now runs
an additional 22-test parity group covering read-only and roundtrip C++ import,
case/project persistence, drag/drop and rotated-port connection interactions,
IEEE9/39/118 layout/zoom stress, power-flow roles, logging preferences,
plotting, sequential runs, EMT canvas editing, and CIM import fixtures. The
same CTest selection passed locally on the current Release build (22/22 in
34.51 seconds). The long network-benchmark verifier stays outside this platform
smoke group; the full local suite remains the broader Linux regression gate.

## QML generic-example lookup experiment (2026-12-04)

A proposed hot-path simplification replaced two calls to
`isGenericCxxExample()` in connection routing and Canvas paint setup with direct
reads of its cached property. The Release build and the focused benchmark-
switching, layout/zoom stress, and large-network interaction tests passed. Three
visible XCB stress runs also passed. Their IEEE118 medians were 4,402 ms layout,
1,289 ms request/zoom/pan batch, 20 ms maximum Canvas paint, 135 ms heartbeat
gap, and 105 ms maximum zoom-button latency. The preceding three-run baseline
was 4,471/1,281/19/133/117 ms for those measures. These small mixed changes do
not establish a performance gain; the source experiment was reverted. The
50 ms responsiveness target remains unmet, so future optimization should follow
profiling evidence rather than this call-site substitution.

## Network validator verifier extraction (2026-12-04)

The 384-line `--verify-network-validator` scenario moved from `main.cpp` into
`NetworkValidatorVerifier`, with its existing command-line entry and assertions
preserved. The Release GUI rebuilt successfully, and both
`dpsim-gui-network-validator` and `dpsim-gui-simulation-error-details` passed.
The refreshed `~/.local` Linux installation passed `VerifyGuiInstall.cmake`,
including runtime-library resolution and all manifest-listed C++ example
sources/executables; the installed theme check passed and the updated desktop
application launched in the active Linux session for interactive review.

## Cross-platform GUI stabilization and validation (2026-12-04)

The target remains one Qt 6/QML/C++ application and CMake build for macOS,
Linux, and Windows. UI behavior, network/domain rules, persistence, and
simulation assembly stay shared. Native packaging and unavoidable OS
integration belong behind small platform boundaries. The same source/domain
limitations for imported or registered C++ examples must apply on every OS;
the GUI must not reinterpret authored example behavior as a different editable
network.

The macOS Release GUI built successfully with Qt 6.12.1. The 22-test GUI parity
group passed locally (54.13 seconds), including C++ import/export and
read-only-import behavior, `.sim` and project roundtrips, component drop and
port connections, IEEE9/39/118 layout interaction, PF roles, logging, plots,
sequential runs, EMT canvas editing, CIM fixtures, and theme consistency. All
59 registered tests have passed across the full-suite run and follow-up runs:
the initial full invocation had two KLU executables that had not been built
and the network benchmark exceeded its 240-second timeout; both KLU tests
passed after building their targets, and the benchmark passed in 334.46 seconds
with a 480-second test timeout. They were not all green in one invocation.

The macOS run exposed QML lifetime and notification issues that are fixed in
the shared code. The parameter editor now snapshots row identity and parameter
metadata before committing an edit, so virtualized delegates cannot change the
target during the update. Event delegates retain their model, controller, and
window context explicitly instead of depending on recycled delegate context.
The artwork cache now mutates plain JavaScript bookkeeping without notifying a
QML property from inside the binding that reads it; this removes the observed
symbol and port-label binding loops. The EMT canvas verifier now selects the
Converters table and enters edit mode before checking the GFM parameter,
matching actual UI state.

The macOS IEEE9/39/118 interaction stress test passed. IEEE118 layout took
6,857 ms, the request/zoom/pan batch 118 ms, the longest zoom call 3 ms, and the
longest Canvas paint 4 ms. Its heartbeat gap peaked at 28 ms. These are one
offscreen run, not a controlled comparison; CPU and RSS telemetry are not
available from this verifier on macOS. An offscreen theme-verifier launch and
check took 0.70 seconds and peaked at 222,265,344 bytes RSS; this is not a
measurement of interactive app startup. Qt emitted a non-fatal `Sans Serif`
font fallback warning in that environment.

The GitHub Actions parity selection now runs on the macOS, Linux, and Windows
matrix jobs. This change was validated only on the current macOS host. The
existing Linux results above are the pre-change baseline; Linux CI and local
Linux reruns against this revision are pending, as are all Windows build,
runtime, and functional checks. No feature should be called fully
cross-platform validated until tests exercise its actual behavior on all three
native operating systems.

## Network Library storage extraction (2026-12-04)

Saved-network indexing, validation history, category selection, compatibility
with older preview records, and available-mode fallback moved from
`GuiController.cpp` into `NetworkLibraryStore`. The QML-facing controller API
and entry map remain in place. Built-in, imported, and saved networks now use
one shared bus/component summary rule. The store accepts an explicit `QSettings`
instance for tests and retains convenience methods using the application’s
standard settings scope.

The Release GUI rebuilt successfully. Three isolated store checks cover
save/update ordering and summary retention, validation history and entry
construction, and stale-file filtering with legacy mode fallback. The focused
macOS CTest group passed 4/4: the new store test, case-file roundtrip, project
persistence, and large-network interactions (which also checks the Network
Library QML save/reopen flow). Linux and Windows execution of this extraction
remain pending. No DPsim Core or numerical solver code changed.

## Logging verifier extraction (2026-12-04)

The logging-preference roundtrip check moved from `main.cpp` into
`LoggingSettingsVerifier`, following the existing verifier-module pattern. Its
CLI option and CTest name remain unchanged, and it still checks persisted
disable and enable states by constructing fresh controllers. The Release build
and focused logging settings test pass on macOS; Linux and Windows execution
remain pending.

## Asynchronous C++ source import (2026-12-04)

The QML C++ import action now resolves the source and checks registered
examples on a Qt worker using captured templates and source-root values. The
controller applies the result on the GUI thread only when the active case
revision still matches. A document-loading overlay reports the operation, and
the CIM/C++ import paths reject overlapping jobs. Synchronous
`importDpsimCpp` remains for integration callers. The macOS Release GUI build
and existing `cpp-import-path` verifier passed using the async entry point;
Linux and Windows validation remain pending.

## C++ parameter policy in the GUI (2026-12-05)

Loaded C++ examples continue to execute as authored, so the GUI does not expose
parameter edits that would be ignored by the standalone simulation path. The
Properties panel and Parameter Overview now share one explanation that tells
users to edit and reload the source; diagram layout and rotation remain
available. The C++ import-path workflow verifies both notices while confirming
the imported example still rotates and preserves that rotation in .sim
save/load. The macOS Release build and focused C++ import-path CTest pass.
Linux and Windows validation remain pending.

## GFM cutoff unit mapping (2026-12-05)

The GFM power-filter editor and saved network configuration use hertz, while
the DP and EMT model APIs expect angular frequency. The shared parameter
scaler now converts hertz to radians per second for both runners and generated
EMT C++; the default displays the equivalent of the existing 100 rad/s model
setting. The focused EMT Canvas verifier confirms an 80 Hz edit generates
502.6548245743669 rad/s. The macOS Release build and the focused
dpsim-gui-emt3-canvas-ui CTest pass. The separate long-run GFM setpoint/stability
issue remains open; Linux and Windows validation remain pending.

## Built-in demo workflow extraction (2026-12-04)

Synchronous and asynchronous built-in CIM demo loading now live in
`GuiControllerExamples.cpp`, including applying the shipped layout cache while
preserving the existing signal batching and saved-project behavior. The
controller constructor and shared logging/query facade remain in
`GuiController.cpp`. The macOS Release GUI build passed. Linux and Windows
validation remain pending.

## Large-network paint coordinate preparation (2026-12-05)

The large-network canvas no longer builds per-paint bus-point and component-
center maps or performs a separate component-center pass. It uses the existing
bus ID lookup, applies a moved-bus preview at lookup time, and computes pixel
coordinates as each item is drawn. This preserves current pan/drag preview
behavior while reducing repeated traversal and temporary map allocation. The
macOS Release GUI builds and the offscreen IEEE9/39/118 layout/zoom stress
workflow passes. In this single macOS run, IEEE118 maximum Canvas JS paint was
2 ms (prepare/connections/components/buses: 0/2/0/1 ms); this is not a before/
after comparison. Linux and Windows performance validation remain pending.

Follow-up compatibility check: the tiled renderer now obtains its bus list
through the same `diagramBuses()` projection as the rest of the canvas. This
keeps imported C++ topologies on their `genericTopology.buses` source instead
of assuming every network stores buses in the top-level configuration. The
macOS Release GUI builds and `dpsim-gui-large-network-interactions` passes;
Linux and Windows validation remain pending.

## Asynchronous C++ export (2026-12-04)

The QML C++ export action now generates source, writes it atomically, and
optionally integrates it into the selected DPsim checkout on a Qt worker using
captured template/configuration snapshots. Registration updates return to the
controller thread after success. The loading overlay and operation guard keep
document imports and exports from overlapping. Synchronous `exportCpp` remains
for integration callers. The macOS Release GUI build and the full 128-example
C++ import/layout/parameter/export verifier passed with its editable-network
export using the async entry point. Linux and Windows validation remain
pending.

## Shared platform-aware keyboard actions (2026-12-04)

Save, Open, Undo, Redo, Find, Copy, Paste, Duplicate, Rotate, fit, reset, and
zoom now use shared QML `Action` objects. File/Edit/View menus and component or
canvas context menus invoke the same actions where their behavior matches.
Qt standard keys supply OS-specific Save/Open/edit/zoom bindings; Duplicate and
Reset use the portable `Ctrl+D` and `Ctrl+0` sequences, which Qt resolves to
Command on macOS and Control on Linux/Windows. The explicit `Meta+` strings
were incorrect in QML on macOS and resolved to Control. File/Edit/View menu
labels and zoom-button tooltips now show the resolved native sequences. The
existing Control plus/minus fallback remains for keyboard layouts that report
Plus, Equal, Underscore, or keypad keys. Canvas editing shortcuts are disabled
while a QML text editor has focus, including the C++ fallback zoom filter.

The macOS Release build passed. Focused `dpsim-gui-large-network-interactions`
and `dpsim-gui-layout-zoom-stress` CTests passed 2/2; the interaction verifier
now checks canvas zoom in/out and verifies zoom does not intercept a shortcut
while the component search field is active. Qt's QML key-sequence probe on
macOS confirmed `Ctrl+0` resolves to `⌘0` and `Meta+0` resolves to `⌃0`. The
macOS Release GUI rebuilt successfully, and the two focused CTests passed
2/2. Linux and Windows shortcut behavior has not yet been rerun on this
revision and remains pending. Native modifier labels and interactive
keyboard-layout checks should be reviewed on each OS before calling this
parity complete.

## Theme verifier extraction (2026-12-04)

The Light/Dark/System palette regression moved from `main.cpp` to the
test-only `ThemeConsistencyVerifier` module. The `--verify-theme-consistency`
entry point, palette assertions, and theme restoration behavior are retained.
The macOS Release build passed and `dpsim-gui-theme-consistency` passed; Linux
and Windows execution remain pending.

## CSV result sampling verifier extraction (2026-12-04)

The synthetic 100,000-sample display-decimation regression moved from
`main.cpp` into test-only `CsvResultSamplingVerifier`. It retains the
`--verify-csv-result-sampling` command and checks the output cap, endpoints,
sample count, and preservation of narrow positive and negative extrema. The
macOS Release build and focused CTest passed; Linux and Windows runs remain
pending.

## Sequential simulation verifier extraction (2026-12-04)

The sequential-run workflow moved from `main.cpp` into the test-only
`SequentialRunsVerifier`, preserving `--verify-sequential-runs` and its checks
for distinct run IDs/CSV files, edited-load result changes, progress reporting,
and editable-canvas plus IEEE9 DP/EMT runs. Build and focused macOS CTest
results passed on macOS, including `dpsim-gui-sequential-runs`; Linux and
Windows execution remain pending. The verifier now also requests cancellation
of a long in-process EMT run, confirms partial results are returned, then
destroys a controller with another EMT worker active and waits for the worker
pool to drain. The expanded test passed five consecutive macOS Release runs
(24.02 seconds total); this exercises worker lifetime and cancellation but is
not a full GUI-close visual test. Linux and Windows lifecycle runs remain
pending.

## Stable DPsim feature configuration headers (2026-12-04)

The generated `dpsim/Config.h` now preserves its combined compatibility
surface while including separate generated `FeatureConfig.h` and `Version.h`
headers. DPsim's internal feature-conditional headers and `Utils.cpp` include
only `FeatureConfig.h`, which is stable across source revisions. This isolates
the Git-revision-bearing `DPSIM_RELEASE` macro from the solver library's normal
translation-unit dependency graph while keeping version macros available to
clients that include `Config.h`.

The macOS Release GUI built and the complete 60-test CTest suite passed in
441.39 seconds, including repeated IEEE118 dynamic benchmarks, IEEE9/39/118
layout stress, project roundtrips, local GUI CGMES fixtures, and PF/DP/EMT
coverage. After a documentation-only commit changed the Git revision, the
incremental build regenerated version metadata and rebuilt GUI objects that
embed the revision; the `dpsim` target remained up to date and no
`dpsim/src` translation unit recompiled. Linux and Windows builds remain
pending.

## Project document schema extraction (2026-12-04)

Project format identity, schema version, document construction, project
fingerprinting, supported legacy-schema upgrades, and JSON collection
validation now live in `GuiProjectDocument`. `GuiController` retains file I/O,
user-facing diagnostics, controller-state mutation, and embedded result-file
materialization. This keeps `.sim` storage policy testable without coupling the
document rules to the `QObject` controller.

The macOS Release build passed. The new project-document unit test and the
case-file roundtrip, layout persistence, and project-persistence CTests passed
4/4. Linux and Windows execution remain pending.

## Platform-neutral application data locations (2026-12-04)

Project recovery and archived plot attachments now resolve writable storage
through Qt's `AppDataLocation` and `AppLocalDataLocation`. If those are
unavailable, the shared resolver uses a portable application subdirectory
under the home location, then Qt's temporary location. The previous fallback
hard-coded `~/.local/share/dpsim-gui`, which only matches one Linux filesystem
convention. This keeps macOS and future Windows paths under Qt's platform
location rules and centralizes fallback order in `GuiPaths`.

The macOS Release GUI rebuilt successfully. The new fallback-order unit test,
project-document test, case-file roundtrip, layout persistence, and project
persistence passed (5/5). Linux and Windows execution remain pending; this
change removes the specific POSIX path assumption but is not a full platform
validation.

## CSV export serialization extraction (2026-12-04)

Power-flow result CSV, dynamic result CSV, and Plot Workspace CSV formatting
now live in `GuiCsvExport`. `GuiController` retains destination selection,
atomic `QSaveFile` handling, logging/status updates, and the full-resolution
solver CSV passthrough. Both the generated result rows and selected workspace
columns continue to stream into the output device instead of assembling a
second full-size byte buffer.

The macOS Release GUI rebuilt successfully. `dpsim-gui-csv-export` checks PF
row formatting and label escaping, dynamic fallback signal units and
non-finite values, missing result handling, and workspace quoting/row lengths.
That test plus project persistence and sequential simulation regressions
passed 3/3. Linux and Windows execution remain pending.

## Plot Workspace layout settings extraction (2026-12-04)

Plot Workspace layouts, logging preferences, canvas scales and symbol style,
and the selected DPsim source root now use the `GuiSettingsStore` Qt Core
service. It owns settings keys, defaults, normalization, parent/child logging
dependencies, and sorted layout-name bookkeeping. `GuiController` retains its
QML-facing properties and commands while delegating settings storage. The
focused test covers settings normalization, logging dependencies, source-root
roundtrip, and workspace layout add/load/remove behavior. The macOS Release GUI
and settings test built; the settings test and Plot Workspace GUI integration
check passed. A full-suite parallel attempt encountered timeouts in the long
network benchmark and DP smoke cases and was stopped before the suite completed.
Linux and Windows settings behavior remains pending.

## Shared platform path resolvers (2026-12-04)

Build-tree detection and installed C++ example manifest, helper executable,
and symbol directory resolution now live in `GuiPaths`. `SimulationAdapter`
uses these shared resolvers instead of owning separate macOS bundle paths and
installed-prefix calculations. The path functions accept explicit roots and
bundle-layout flags, so both bundle and non-bundle path rules can be checked on
the current host. The macOS Release GUI rebuilt and the focused `dpsim-gui-paths`
test passed. Linux and Windows native layout validation remains pending.

## IEEE9 shared-network source adapter (2026-12-04)

The legacy IEEE9 base-component conversion and its unit conversions are now
isolated in `DpsimIeee9NetworkAdapter`; `GuiController::runSimulation()` keeps
validation, user-facing errors, and result lifecycle while delegating the
source-specific network input mapping. The adapter returns the same generic
network runner input and leaves shared simulation and solver paths unchanged.
The macOS Release GUI and adapter test built, and the focused conversion test
passed. Linux and Windows execution of this source adapter remain pending.

## Network Library presentation extraction (2026-12-04)

The Network Library window is now a standalone `NetworkLibraryWindow.qml`
component registered by the shared Qt QML module. It owns its category,
search, mode filter, model, and filtering logic; the main window now supplies
the controller and theme colors and handles open/import requests through
signals. This removes the library's presentation and transient filter state
from `Main.qml` while preserving the existing object names used by the GUI
verifier. The macOS Release GUI built and the focused `emt3-canvas-ui`
integration verifier passed after correcting a controller-property naming
collision found by the first run. Linux and Windows runtime validation remain
pending.

## Parameter Overview presentation extraction (2026-12-04)

The detached Parameter Overview window now lives in the reusable
`ParameterTableWindow.qml` component. It receives the application window and
controller explicitly and emits a request for the existing bulk-edit dialog.
The parameter table model and edit rules remain owned by the shared main
window/controller boundary, so this is a presentation extraction without a
data-model rewrite. The macOS Release GUI built and the focused Blank Canvas
integration verifier passed, including parameter tabs, editing, and sizing.
Linux and Windows runtime validation remain pending.

## Plot Workspace presentation extraction (2026-12-04)

The multi-plot workspace and its export dialog now live in
`PlotWorkspaceWindow.qml`. The host exposes the existing workspace state and
commands; the component owns its visual tree and provides an explicit image
capture method for export. The first focused run revealed the old host-side
export path reaching directly into a QML child ID, so that dependency was
replaced by the component method. The macOS Release GUI rebuilt and the
`plot-workspace` integration verifier passed, including export and persistence
flows. Linux and Windows runtime validation remain pending.

## Logging behavior verifier extraction (2026-12-04)

The activity severity and logging checkbox checks now live in
`LoggingBehaviorVerifier`, leaving `main.cpp` to preserve and dispatch the
existing `--verify-activity-severity` and `--verify-logging-checkbox` flags.
The verifier restores the user's logging preferences after its checkbox
interaction. The macOS Release GUI rebuilt, and both focused logging behavior
checks passed. Linux and Windows verifier execution remain pending.

## Parameter table model extraction (2026-12-04)

Parameter classification, bus and component display names, model/parameter
labels, display formatting, and row construction now live in the stateless
`ParameterTableModel.js` module. The main QML passes network configuration,
the C++-example classification, and template identity as explicit inputs;
selection, filtering, and edit lifecycle remain in the application window.
This removes network interpretation from the presentation file while keeping
its QML-facing helper names. The macOS Release GUI built and the focused Blank
Canvas/Parameter Overview integration verifier passed. Linux and Windows
validation remain pending.

## Editable-network parameter editing boundary (2026-12-05)

Editable-network load, generator, and additional line/transformer updates now
live in `EditableNetworkParameterEditor`. `ComponentParameterEditor` dispatches
Canvas, CIM transformer, and IEEE9 base-component edits to their source
policies, then delegates the remaining editable case data to this service.
The macOS Release GUI builds and `dpsim-gui-large-network-interactions` passes.
Linux and Windows validation remain pending.

## Plot render-cache verifier extraction (2026-12-04)

The 100,000-point plot render-cache check now lives in
`PlotRenderCacheVerifier`, with `main.cpp` dispatching the unchanged
`--verify-plot-render-cache` flag. Its visual-item lookup is local to the
verifier instead of relying on the startup file's shared test helper. The
macOS Release GUI rebuilt and the focused plot render-cache check passed.
Linux and Windows verifier execution remain pending.

## Project result attachment packaging extraction (2026-12-04)

`GuiProjectAttachments` now prepares a portable workspace by embedding
referenced plot snapshots and full-resolution result files, while enforcing the
existing per-file and project size limits. `GuiController::saveCase()` retains
the QML-facing save workflow, user error reporting, project serialization, and
atomic file write. The same service restores attachments and rolls back any
partially materialized result files if a project cannot be loaded; the
controller supplies its snapshot archive callback and applies state only after
restoration succeeds. The attachment service uses Qt file, JSON, compression,
and container APIs and does not depend on operating-system-specific paths. The
macOS Release GUI rebuilt successfully. Linux and Windows builds and project
save/load runtime validation remain pending.

## Logging settings popup extraction (2026-12-04)

The simulation logging popup now lives in `LoggingSettingsPopup.qml`, with its
controller and host window passed as explicit properties. `Main.qml` continues
to coordinate popup visibility and mutual exclusion, while the component owns
the logging controls and presentation. The macOS Release GUI rebuilt, and the
focused logging checkbox interaction passed, including disabled-child state
and preference changes. Linux and Windows runtime validation remain pending.

## Simulation settings popup extraction (2026-12-04)

Simulation appearance, symbol style, and canvas sizing controls now live in
`SimulationSettingsPopup.qml`. The host window and controller are explicit
inputs; `Main.qml` continues to own popup coordination and persisted visibility
state. The macOS Release GUI rebuilt, and the focused EMT canvas UI check passed
with the settings popup visible while the canvas and results dock remained
available. Linux and Windows runtime validation remain pending.

## Scheduled Events popup extraction (2026-12-04)

The Scheduled Events editor now lives in `ScheduledEventsPopup.qml`. It gets
the application window and controller explicitly; the host retains event
support rules, target and unit formatting, and the editable network data. This
keeps domain-specific event behavior in its existing owner while removing the
popup layout from `Main.qml`. The macOS Release GUI rebuilt, and the EMT canvas
UI interaction check passed with the events popup available alongside the
canvas and results dock. Linux and Windows runtime validation remain pending.

## Standard shortcut presentation compatibility (2026-12-04)

Shortcut hints now bind through Qt Quick Controls' `sequences` property instead
of its single `sequence` property. This preserves all key bindings associated
with Qt standard keys and removes startup warnings that indicated alternate
platform bindings were being dropped. The macOS Release GUI rebuilt, and the
canvas settings launch verifier passed without the shortcut binding warnings.
Linux and Windows native shortcut presentation remains pending.

## Shared component model labels (2026-12-04)

The SSN parameter overview labels now come from `ComponentModelRegistry`, the
same registry the simulation runner uses to validate PF/DP/EMT model support.
`GuiController` exposes the registry label to QML, and the parameter table
caches one lookup per component kind while building rows. This removes the
duplicated SSN label map from `ParameterTableModel.js` while preserving the
existing labels and generic fallback. The macOS Release GUI rebuilt, and the
focused EMT canvas UI check passed, including Parameter Overview labels and
SSN editing. Linux and Windows runtime and numerical validation remain pending.

## C++ example integration extraction (2026-12-04)

Imported-example registration and the CMake/source-file integration used by
the C++ exporter now live in `DpsimCppExampleIntegration`. The controller
retains the user workflow and error presentation, and the helper uses Qt file
and path APIs so the shared implementation does not depend on POSIX process or
filesystem behavior. The macOS Release GUI rebuilt; the focused C++ verifier
imported all 128 eligible examples and passed editable-canvas export. Repeated
topology loading initially exposed warnings for intentionally unillustrated
components, which were sending empty URLs to the SVG provider. `SymbolImage.qml`
now clears the source for those cases. Repeating the same verifier still passes
for all 128 examples, and the captured output contains no provider failures.
Linux and Windows runtime validation remain pending.

## Plot-run snapshot service extraction (2026-12-04)

Plot result archive writes and snapshot reads now live in
`GuiPlotRunSnapshots`, with synchronous and asynchronous controller paths
sharing the same JSON parser and missing-full-resolution-data reporting. The
controller keeps its QML-facing API and log/event behavior, and the archive
path and JSON representation remain unchanged. The macOS Release GUI target
rebuilt successfully. Linux runtime behavior and Windows validation remain
pending; the existing `build-macos-check` tree could not regenerate because
`dpsim-fmi/CMakeLists.txt` is absent, so the build used the configured
`build-macos-gui` tree instead.

## C++ network export conversion extraction (2026-12-04)

The conversion from imported network data into the editable three-phase C++
export model now lives in `DpsimCppNetworkAdapter`. `GuiController` retains
export eligibility, file selection, and user-facing errors, while the adapter
owns the network-to-component mapping and voltage-base conversion. This keeps
the C++ export representation independently reviewable without changing its
format or controller workflow. macOS Release build validation is pending for
this follow-up. The macOS Release GUI target rebuilt successfully.

## Native project save service extraction (2026-12-04)

`.sim` result attachment preparation, versioned document creation, the shared
512 MiB file limit, and atomic file writing now live in `GuiProjectStore`.
`GuiController` retains recovery and saved-project state transitions and
continues to present the same errors to the user. Loading uses the same shared
file-size limit. The macOS Release GUI target rebuilt successfully;
Linux runtime and Windows validation remain pending.

Project reading now uses the same service for size checks, JSON/schema upgrade,
catalog and collection validation, and embedded result restoration. The
controller applies the loaded model to live UI state only after that operation
succeeds, preserving the existing no-partial-load behavior. The macOS Release
GUI target rebuilt after the save/load extraction; Linux project workflows and
Windows validation remain pending.

## Large-network interaction verifier extraction (2026-12-04)

The IEEE39/IEEE118 GUI interaction workflow now lives in
`LargeNetworkInteractionsVerifier`; `main.cpp` retains the existing
`--verify-large-network-interactions` dispatch and passes the active window.
The CLI and CTest names, exercised interactions, and assertions are unchanged.
The macOS Release GUI rebuilt and the focused interaction CTest passed; Linux
and Windows verifier execution remain pending.

## Shared CanvasModel QML library (2026-12-04)

`CanvasModel.js` contains only input-driven projection functions, so it now uses
`.pragma library` and shares one evaluated script library across importing QML
documents. The macOS Release build no longer emits Qt's per-document
reevaluation warning for this file. Layout/zoom stress and large-network
interaction checks passed 2/2; no timing improvement is claimed without a
comparison profile. Linux and Windows validation remain pending.

## Time-series CSV reader service (2026-12-04)

CSV discovery/parsing, signal-unit classification, real/imaginary magnitude
combination, display decimation, and optional canvas voltage RMS construction
now live in `GuiTimeSeriesCsvReader`. `DpsimSimulationAdapter` retains its
existing decimation API as a forwarding wrapper and owns process orchestration.
The focused reader fixture passed for parsed series, unit ordering, RMS-per-unit
construction, and endpoint/extrema-preserving decimation. Existing CSV sampling
and sequential-run CTests passed 2/2; the macOS Release GUI rebuilt. Linux and
Windows behavior remains pending.

Canvas RMS phase lookup now builds a first-name-to-series index once, preserving
the previous first-match rule while avoiding a full series scan for each phase
of each bus. The reader fixture and focused adapter workflows still pass; no
performance gain is claimed without a comparison profile.

## CIM export service extraction (2026-12-04)

Network normalization and RDF/XML serialization now live in
`DpsimCimExporter`. The controller retains output selection, error presentation,
and success status; the exporter receives the selected template and model data
and returns structured errors. The CIM document mappings and numeric values are
unchanged. The macOS Release GUI target rebuilt successfully. Linux import/export
behavior and Windows validation remain pending.

## CIM RDF/XML reader extraction (2026-12-04)

Low-level RDF/XML profile reading now lives in `DpsimCimRdfReader`, including
namespace detection, local-name attribute handling, repeated fields, and
cross-profile object merging. The controller keeps source selection, CGMES
profile compatibility decisions, domain mapping, and live-model application.
The macOS Release GUI target rebuilt successfully. Linux and Windows import
behavior remain pending.

## CIM domain adapter extraction (2026-12-04)

CGMES profile assessment and electrical object mapping now live in
`DpsimCimNetworkAdapter`. It takes the reader's merged object graph and
returns the editable network configuration, import notices, or structured
validation errors. The controller now owns archive/file selection and applies
the completed configuration only after conversion succeeds. The macOS Release
GUI target rebuilt successfully; Linux and Windows import/numerical parity
remain pending.

## Canvas source projection extraction (2026-12-04)

The source-specific conversion from built-in, imported C++, and EMT network
configuration into canvas component blocks now lives in `CanvasModel.js`.
`Main.qml` provides the current template/configuration inputs and retains
selection, interaction, and rendering. This creates a single reviewable model
projection boundary without changing source restrictions or block metadata.
The macOS Release GUI target rebuilt successfully; Linux and Windows canvas
behavior remain pending.

## Canvas source projection extraction (2026-12-04)

The source-specific conversion from built-in, imported C++, and EMT network
configuration into canvas component blocks now lives in `CanvasModel.js`.
`Main.qml` provides the current template/configuration inputs and retains
selection, interaction, and rendering. This creates a single reviewable model
projection boundary without changing source restrictions or block metadata.
macOS QML build validation is pending; Linux and Windows canvas behavior remain
pending.

## Large-network canvas stroke batching (2026-12-04)

The large-network canvas now accumulates connection geometry in draw order and
strokes adjacent connections together when their color and dash style match.
Route selection, endpoint calculation, bends, colors, and transformer dash
patterns are preserved. Canvas scale, symbol style, and theme are read once per
paint instead of once per connection where applicable. The macOS Release GUI
target rebuilt successfully. Runtime visual/performance comparison and Linux
and Windows validation remain pending; no speedup is claimed from the build
alone.

## Large-network canvas viewport culling (2026-12-04)

The tiled large-network Canvas now skips component and bus glyphs outside the
visible scene rectangle and omits connection paths whose complete routed bounds
fall outside an expanded viewport. The full model and route data remain
available while panning; only paint work is culled. The canvas also reads zoom,
symbol style, and theme once per paint for the overlay loops. The macOS Release
GUI target rebuilt successfully. Interactive viewport behavior and runtime
performance comparison, plus Linux and Windows validation, remain pending.

## Large-network canvas path-buffer allocation reduction (2026-12-05)

Large-network connection repaint no longer allocates a separate JavaScript
array for each visible route. It appends each ordered subpath to a flat
style-group coordinate buffer and uses explicit separators while stroking,
preserving route vertices, color/dash grouping, and draw order. Non-routed
orthogonal paths use endpoint bounds for viewport culling, avoiding a second
pass over their generated points. The macOS Release GUI target builds, and the
layout/zoom stress and component-port-connection workflows pass (2/2). The
stress run used the offscreen backend and is not representative of desktop paint
latency; a controlled visible-session comparison and Linux/Windows validation
remain pending, so no speedup is claimed.

## Component parameter edit service extraction (2026-12-04)

The source-specific editable-key rules, parameter validation, configuration
mutation, transformer ratio recalculation, and update-message selection now live
in `ComponentParameterEditor`. `GuiController::setComponentValue()` remains the
QML-facing boundary and retains finite-value rejection, configuration change
notification, and activity logging. The macOS Release GUI target rebuilt
successfully. Parameter-edit interaction and numerical propagation checks on
Linux and Windows remain pending; this extraction does not claim end-to-end
parameter parity.

`ComponentParameterEditor` now also owns batch-edit value lookup and generic
numeric range validation. `GuiController` retains batch orchestration, undo
snapshot creation, and rollback if an applied value does not match the request.
The macOS Release GUI target rebuilt successfully; functional parameter-edit
regressions were not rerun in this implementation-focused pass.

## Platform-native primary modifier for canvas commands (2026-12-04)

Duplicate, reset-zoom, and the international keyboard-layout aliases for canvas
zoom now resolve their primary modifier from `Qt.platform.os`: Meta on macOS,
Control on Linux and Windows. All sequences still trigger the shared `Action`
objects used by menus, and the existing text-editor guards remain in place. The
macOS Release GUI target rebuilt successfully. Runtime shortcut behavior on
macOS, Linux, and Windows still requires interactive validation.

## Shared component and bus deletion actions (2026-12-04)

Component and bus deletion now use shared QML `Action` objects from the Edit
menu, context menus, and Delete key. Backspace remains an alias that triggers
the same action. Existing editability and text-editor focus checks remain on
the actions, and right-click selection continues to target the context item.
The macOS Release GUI target rebuilt successfully; interactive mouse/keyboard
validation remains pending.

## Shared auto-layout action (2026-12-04)

Auto-layout now uses one QML `Action` from the View menu, canvas context menu,
and canvas toolbar. Layout-running, EMT-canvas, and running C++-example
eligibility are defined once on the action. The macOS Release GUI target
rebuilt successfully; interactive command parity remains pending.

## Scheduled-event editor extraction (2026-12-04)

`CanvasEventEditor` now owns supported event-target selection, default event
construction, edit-key/value validation, and event removal against a supplied
configuration map. `GuiController` retains its QML API and applies result
invalidation, change notifications, and user-facing log messages after the
service reports a change. The macOS Release GUI target rebuilt successfully;
interactive event editing and Linux/Windows validation remain pending.

## Shared scheduled mechanical-power support (2026-12-04)

Scheduled mechanical-power eligibility for normal DP/EMT runs now comes from
the registered domain model and is shared by the QML target picker, event
editor, and network runner validation. This removes the UI's separate list,
which could drift from the models assembled by the runner. The generated EMT
C++ path retains its narrower set of supported attributes behind the same
service, so its established backend limitation stays explicit. The macOS
Release GUI target rebuilt successfully; interactive simulation behavior and
Linux/Windows validation remain pending.

## Native canvas zoom shortcut filter (2026-12-04)

The application-wide canvas zoom event filter has been moved out of the
startup translation unit into `GuiCanvasZoomShortcutFilter`. It retains the
existing keyboard-layout handling and text-editor focus guard, tracks the
QML root window through `QPointer`, and uses Command on macOS and Control on
Linux and Windows to match the QML shortcut actions. The focused keyboard
verifier now constructs platform-matching events. The macOS Release GUI target
rebuilt successfully; interactive behavior and Linux/Windows builds remain
pending.

## Platform startup adapter (2026-12-04)

macOS startup-only setup for the Dock icon and bundled Graphviz plugin path now
lives in `GuiPlatformIntegration::initialize`. `main.cpp` calls one shared
entry point, while platform-specific behavior remains behind compile-time
guards in the adapter. The application bootstrap no longer includes macOS
framework details. The macOS Release GUI target rebuilt successfully;
interactive startup validation and Linux/Windows builds remain pending.

## Central dynamic SSN capability (2026-12-04)

Three-phase SSN eligibility now comes from `ComponentModelRegistry` for DP and
EMT. The registry classifies standard SSN names and the two audited exceptions
whose model class names omit the SSN marker: state-space VSI and piecewise
inductor. `DpsimNetworkRunner` uses the capability for dynamic mapping checks,
so model selection and SSN eligibility no longer have separate owners. Build
validation passed on the macOS Release GUI target; dynamic verification and
Linux/Windows validation remain pending.

## Cache the Canvas component projection (2026-12-04)

The Canvas component projection is now a readonly QML-derived snapshot whose
inputs are the selected template, configuration, and C++ example
classification. Repeated paint, hit-test, and selection calls reuse the same
projected block records; a configuration or template change reevaluates the
binding. The projection consumes the root's shared bus-ID index instead of
constructing a duplicate map. This removes repeated projection work without
changing model data or drag-preview ownership. The macOS Release GUI target
rebuilt successfully; runtime performance comparison and Linux/Windows
validation remain pending.

## Index Canvas bus endpoints (2026-12-04)

The non-tiled Canvas previously searched the displayed bus array once for each
cable endpoint. It now builds one bus-id lookup from the current per-paint bus
array and uses direct lookups when deriving endpoint positions. The index keeps
the previous first-match behavior for duplicate bus IDs and is built after drag
preview projection, so moving a bus continues to update cable endpoints during
the drag. The macOS Release GUI target rebuilt successfully; runtime
performance comparison and Linux/Windows validation remain pending.

## Atomic component batch edits (2026-12-04)

Batch editing now validates by applying the requested changes to a private
configuration copy with the same component-specific constraints used by
single edits. `ComponentParameterEditResult` distinguishes an accepted
no-op from a rejected edit, allowing duplicate values without weakening
validation. Once every edit succeeds, the controller publishes the new
configuration once, emits one set of edit logs, and records one undo command.
Rejected batches never notify the UI of an intermediate model and need no
rollback. The macOS Release GUI target rebuilt successfully; interactive bulk
editing and Linux/Windows validation remain pending.

## Cache EMT catalog descriptors (2026-12-04)

The EMT component catalog is now materialized once per process, and a
kind-to-descriptor hash is initialized from that catalog on first lookup.
`NetworkValidator` and `GuiController` share the descriptor lookup instead of
rebuilding and scanning the sorted catalog for each component. Catalog content
and ordering are unchanged. The macOS Release GUI target rebuilt successfully;
runtime performance comparison and Linux/Windows validation remain pending.

## Shared Qt child-process shutdown (2026-12-04)

External build, generated EMT, and imported C++ processes now use one
`GuiProcessControl` helper for graceful termination, forced termination, and
the final exit wait. Cancellation reports a clear error if the child remains
alive after both phases instead of continuing result handling while it may
still be writing. The helper uses Qt `QProcess` operations only. The macOS
Release GUI target rebuilt successfully; process-cancellation behavior and
Linux/Windows validation remain pending.

## Windows build-tree path classification (2026-12-04)

`GuiPaths::runningFromBuildTree` now normalizes native separators before
checking whether the executable lives in the build GUI directory, and uses
case-insensitive comparison on Windows while keeping case-sensitive behavior
on macOS and Linux. This prevents drive-letter or directory-case differences
from selecting installed resource paths for a build-tree executable. macOS
Release GUI build passed; Windows compile-time and runtime validation remain
pending.

## Skip allocation of off-screen routed paths (2026-12-04)

Large-network Canvas painting now checks stored route bounds before copying
route points into temporary path arrays. Routes outside the expanded viewport
are discarded before those per-point objects are created; visible routes keep
the same endpoints, bends, grouping, and draw order. The macOS Release GUI
target rebuilt successfully. Interactive visual comparison, performance
measurement, and Linux/Windows validation remain pending; no speedup is
claimed from compilation alone.

## Portable C++ preview inputs (2026-12-04)

C++ topology previews now prepare their isolated `configs` and `dpsim`
directories by copying the small input trees through Qt file APIs. The previous
`QFile::link` calls relied on Unix symbolic-link behavior; Qt documents that
this API creates Windows shortcuts, which are not transparent directory links
for the child executable. Preview setup now fails with a useful message and
removes the partial workspace if required files cannot be copied. The macOS
Release GUI target rebuilt successfully; Windows preview behavior remains
pending native validation.

## Qt-managed CSV result paths (2026-12-04)

The network runner and IEEE9 power-flow result readers now stream CSV lines
through `QFile` using the original `QString` path instead of converting the
path to a narrow `std::string` for `std::ifstream`. This keeps user data
directories with non-ASCII names usable across platforms while preserving the
existing row parsing and numeric calculations. The macOS Release GUI target
rebuilt successfully; result loading under non-ASCII paths and Linux/Windows
validation remain pending.

## Shared locale-independent CSV numbers (2026-12-04)

CSV numeric cells now use one classic-locale parser in both the network and
IEEE9 power-flow readers. The IEEE9 reader no longer uses locale-sensitive
`std::stod`, which could interpret decimal points differently under regional
settings; malformed or trailing text is rejected consistently. macOS Release
GUI build passed; runtime results under non-default locales and Linux/Windows
validation remain pending.

## Cache routed connection bounds (2026-12-04)

The large-network Canvas now computes each stored route's normalized bounds
once and reuses them across paints and viewport movement. The cache is cleared
when configuration or template changes, while scene scaling is applied to the
cached normalized values at draw time. Off-screen routes can therefore be
rejected without rescanning their route points on every paint. The macOS
Release GUI target rebuilt successfully; visual/performance comparison and
Linux/Windows validation remain pending, so no runtime speedup is claimed.

## Native simulation log paths (2026-12-04)

The GUI now converts its Qt result directory to a native filesystem path before
passing it to the shared DPsim logger. The logger exposes a `setLogDirPath`
API, reads the Windows environment value in its native wide form, and uses a
native-path file sink. DPsim CSV and solver-diagnostic outputs join filenames
using filesystem paths instead of rebuilding them from narrow strings. The
legacy string setter remains for existing C++ examples and clients. The macOS
Release GUI build passed; Linux and Windows path behavior, including Unicode
user directories, remains pending native validation.

## Shared parameter edit eligibility (2026-12-04)

The Parameter Overview now asks `ComponentParameterEditor` whether each
displayed value is actually editable for the current network source and
component. Values that the backend rejects are shown read-only, including
IEEE9 slack active power and parameters unsupported by the current template.
Bulk-edit choices now include only parameters that every selected component
can edit. The same capability check now runs during batch validation, before
any edits are applied, so one unsupported field cannot cause a partially
applied bulk operation. This removes a separate QML allowlist from the
effective editability decision while preserving its existing presentation and
candidate fields. The macOS Release GUI target rebuilt successfully. Runtime
parameter interaction and Linux/Windows validation remain pending; this change
has not been exercised through the UI in this pass.

## Text-input Escape handling extraction (2026-12-04)

The application-wide text-input Escape filter now lives in
`GuiTextInputEscapeFilter` instead of the startup translation unit. It resolves
the active Qt Quick text editor consistently across focus and key events and
claims Escape during shortcut override when an editor has an uncommitted
value, so a popup close shortcut does not commit that edit first. The macOS
Release GUI target rebuilt successfully. The focused canvas UI verifier showed
the timestep text returning to its original value and the configuration
remaining unchanged, but could not activate the top-level window (`active=0`,
no focus object), so native interactive validation remains pending.

## Shared Parameter Overview projection (2026-12-04)

The QML parameter table previously carried its own candidate-field lists for
base networks and native EMT components while `ComponentParameterEditor`
separately determined whether a displayed field could be changed. Candidate
projection now runs through `ComponentParameterEditor::isDisplayable`, exposed
to QML by `GuiController`; this keeps model-source and component-kind display
rules in the C++ domain/editor boundary. The QML layer continues to format
labels and values, and uses `isEditable` for write availability. The macOS
Release GUI target rebuilt successfully. The base-network field sets are
cached as function-local static sets, avoiding repeated allocation while
projecting each numeric parameter row. Interactive presentation and native
Linux/Windows validation remain pending.

## Network Library projection ownership (2026-12-04)

`GuiController::networkLibraryEntries` now delegates Network Library row
assembly to `NetworkLibraryStore`. The QML-facing controller method remains
unchanged, while example, saved-project, validation-status, and current
unsaved-import rows are composed beside the store's existing project and
validation rules. This reduces UI-facade responsibility without changing the
Network Library data shape. The macOS Release GUI build passed; interactive UI
and Linux/Windows validation remain pending.

## Direct component model lookup (2026-12-04)

`componentModelForDomain` now reads the selected PF, DP, or EMT model directly
from the shared registry entry instead of constructing a complete `QVariantMap`
and mapped-domain list for every lookup. Model names and domain support are
unchanged; the per-component runner path avoids building unused metadata. The
macOS Release GUI target rebuilt successfully; numerical and Linux/Windows
validation remain pending, and no runtime speedup is claimed without a
measurement.

## Plot Workspace image export service (2026-12-04)

PNG, PDF, and SVG snapshot serialization, UUID temporary-image path generation,
and guarded temporary-file cleanup now live in `GuiPlotImageExport`. The
controller retains its QML-facing methods and user activity messages, while
the service owns Qt image/file format handling. The export path continues to
use `QSaveFile` for atomic output. The macOS Release GUI target rebuilt
successfully; interactive export and Linux/Windows validation remain pending.

## Built-in logging verifier extraction (2026-12-04)

The `--verify-built-in-logging` simulation matrix now lives in
`LoggingBehaviorVerifier`; the entry point retains only command dispatch. The
verifier keeps the same IEEE39/IEEE118 EMT cases, logging toggles, signal-count
checks, and exit behavior. The macOS Release GUI target rebuilt successfully;
runtime verification and Linux/Windows validation remain pending.

## Output-retention verifier extraction (2026-12-04)

The temporary-directory cleanup scenario for `--verify-output-retention` now
lives in `GuiOutputRetentionVerifier`; `main.cpp` keeps the command dispatch.
It still creates old generated CSV/run-folder fixtures, exercises the
production retention policy, and checks that plot archives are preserved.
The macOS Release GUI target rebuilt successfully; runtime verification and
Linux/Windows validation remain pending.

## Single-instance verifier extraction (2026-12-04)

The `--verify-single-instance` process-launch scenario now lives in
`SingleInstanceVerifier`; `main.cpp` keeps the separate client-mode dispatch
and normal application startup. The verifier still starts a second native GUI
process, checks activation of the first instance, and enforces the existing
timeouts. The macOS Release GUI target rebuilt successfully; runtime process
behavior passed `--verify-single-instance` with an offscreen native child
process; Linux/Windows validation remains pending.

## SSN RLC PF verifier extraction (2026-12-04)

The focused `--verify-ssn-rlc-pf` model check now lives in
`DpsimSimulationVerifier`; `main.cpp` keeps the command dispatch. The
50/60 Hz frequency-equivalent impedance cases and zero-capacitance rejection
remain unchanged. The macOS Release GUI target rebuilt successfully; numerical
verification passed for both frequencies, with zero capacitance rejected;
Linux/Windows validation remains pending.

## DP/EMT command verifier extraction (2026-12-04)

The GFM stability/diagnostic and IEEE39/IEEE118 benchmark command group now
lives in `DpsimSimulationVerifier`. `main.cpp` passes its argument list to the
domain verifier and returns only when a supported command was handled; normal
startup and adjacent GUI verifiers keep their existing dispatch. The macOS
Release GUI target rebuilt successfully. Runtime/numerical execution of these
commands passed `--verify-dp-gfm-stability` on macOS, including DP/EMT event
response and P/Q parity; the broader benchmark command and Linux/Windows
validation remain pending.

## Run CSV file export service (2026-12-04)

Run-result CSV path selection, atomic output, full-resolution solver CSV copy,
and serialized-result fallback now live in `GuiResultCsvExport`. The controller
retains the running/no-results guard, status updates, and user activity messages.
The focused CSV export test passed for an exact full-resolution source copy;
the macOS Release GUI target rebuilt successfully. Interactive export and
Linux/Windows validation remain pending.

## Asynchronous run CSV export (2026-12-04)

The GUI's Save Run as CSV action now snapshots the completed results and sends
file copying/serialization to Qt's worker pool. The UI shows a saving state,
prevents closing the application or starting a new simulation until the export
finishes, and reports success or failure in the existing status and log areas.
The synchronous controller entry point remains available to integration
callers. The macOS Release GUI target rebuilt successfully; interactive export
and Linux/Windows validation remain pending.

## Result CSV destination fallback (2026-12-04)

When no explicit destination is supplied, result CSV saving now tries Qt's
Downloads, Documents, and home locations in order, continuing if a location
cannot be created or opened for atomic output. Status text no longer claims the
file was saved in Downloads when a fallback directory was used. The macOS
Release GUI build and focused CSV export CTest passed; native Linux/Windows
directory behavior remains pending. Filenames also include the run ID and a
per-export UUID, so repeated saves cannot overwrite an earlier run export.

## Bounded simulation process output (2026-12-04)

Generated EMT, standalone C++ build, preview, and run processes now have their
stdout/stderr drained while active. Diagnostics retain a 1 MiB tail with an
explicit truncation marker; the generated EMT progress parser also caps an
unfinished line buffer. This prevents process logs from growing without bound
in `QProcess` and completed result maps while keeping recent failure context.
The macOS Release GUI rebuilt and the focused output-capture CTest passed.
No runtime memory reduction is claimed without a process-level measurement;
the existing `--verify-cpp-import-export` workflow also passed with 128/128
examples imported, layout and parameter overview checks passing, and editable
export confirmed. Linux/Windows validation remains pending.

## Asynchronous Plot Workspace exports (2026-12-04)

Plot Workspace CSV serialization and atomic file output now run on Qt's worker
pool from a captured column snapshot. PNG/PDF/SVG snapshot conversion and file
output also run on the worker after QML captures the image. The Plot Workspace
window displays an export overlay and stays open until the active write
finishes; temporary snapshots are cleaned up on completion and failed startup.
CSV file-writing ownership is shared through `GuiCsvExport`; synchronous entry
points remain available to integration callers. The macOS Release GUI target
and `--verify-plot-workspace` passed, including the asynchronous CSV path.
Interactive image export and Linux/Windows validation remain pending.

## Plot Workspace snapshot loading and binding cleanup (2026-12-04)

QML plot-data getters no longer start archived-run I/O while ComboBox and chart
bindings are evaluating. Snapshot requests now start from explicit workspace
open, tile run/compare selection, and workspace restoration actions. The focused
Plot Workspace verifier now waits for successful and missing-snapshot results
to resolve asynchronously. Its macOS Release run passed without the repeated
binding-loop warnings seen before the change; Linux and Windows validation
remain pending. Closing the workspace clears the visibility state, so archived
snapshots are not loaded while its separate window is hidden.

## Canvas drag-preview allocation reduction (2026-12-04)

Canvas drag previews now keep every unchanged bus/component object shared and
copy only the moved item, instead of cloning every item's properties during
each pointer-move repaint. A missing preview target returns the original list.
The macOS Release GUI target rebuilt successfully; component-drop,
rotated-port-connection, and large-network interaction verifiers passed.
No frame-time improvement is claimed without a before/after profile; Linux and
Windows validation remain pending.

## Simulation preflight ownership (2026-12-04)

`GuiSimulationPreflight` now prepares the run configuration, collects network
validation warnings and errors, checks imported CGMES SSN parameter coverage,
and translates Canvas and benchmark network inputs before execution. The
controller retains error highlighting, validation history, user-facing
messages, and the asynchronous worker lifecycle. The macOS Release GUI build
passed; the focused Canvas, network-validator, and sequential-run CTests passed.
The first CTest network-benchmarks subprocess was terminated after about 23
seconds before reporting a result. The standalone verifier then completed the
IEEE39/IEEE118 PF, DP, EMT, load-step, setpoint, switch-event, and added-GFM
checks in 300.53 seconds on macOS. `/usr/bin/time -l` reported a maximum
resident set size of 2.12 GiB and zero swaps. The CTest wrapper termination
remains unexplained. No `examples/cim/` files were edited or executed. Linux
and Windows validation remain pending.

## Generator setpoint editor policy (2026-12-04)

The Blank Canvas property editor previously repeated the same list of
generator kinds six times to decide whether rated-power, active-power, and
voltage labels and inputs should appear. That UI policy now lives in
`PropertiesEditorState.qml`, and all six bindings call the same predicate. The
shared list also removes a duplicate `synchronous-generator-4pcm` entry. The
macOS Release GUI build, EMT canvas UI, and network-validator checks passed
(2/2); Linux and Windows validation remain pending.

## Imported C++ auto-layout parity (2026-12-04)

The C++ example parity check previously verified the imported canvas and zoom
but did not invoke Auto Layout on that source. `cpp-import-path` now moves one
imported topology block, triggers the shared QML Auto Layout action, waits for
the background layout, and verifies that routes and canvas dimensions are
applied while bus/component counts remain stable. That workflow exposed a
missing boolean metadata value in read-only C++ parameter rows; the property
checkbox now treats only explicit `true` as visible, removing the QML runtime
warning without enabling an unsupported edit. The macOS Release build plus the
C++ import-path and Blank Canvas UI checks passed (2/2). Linux and Windows
validation remain pending; the verifier uses
`examples/cxx/Imported/ieee9_roundtrip.cpp` and does not touch `examples/cim/`.

## Cross-source component rotation and CIM canvas cache repair (2026-12-04)

The shared rotate command now supports Blank Canvas, built-in networks,
imported CIM networks, and loaded C++ topology. macOS Release checks cover
Blank Canvas and all built-in project round-trips, C++ import and project
round-trip, and QML rotate-action paths. The CIM canvas verifier now selects
and rotates an equipment block through the shared QML action after PF, then
checks electrical-state preservation plus `.sim`
save/load for the bundled IEEE9/39/118 imports (3/3 passed). This exposed a
QML runtime error where `NetworkCanvasView` attempted to write the route cache
onto the root window even though `CanvasGeometryState` owns it. Cache resets
now call through the existing state boundary, restoring successful imported
CIM auto-layout. Interactive mouse/keyboard review and Linux/Windows validation
remain pending. Replacing the document now clears the full canvas selection,
including its displayed name and type, even when a new model reuses the same
bus or component ID. The combined benchmark, component-drop, project-persistence,
C++ import, and IEEE9/39/118 CIM canvas checks passed (7/7);
`examples/cim/` was not touched or executed.

## C++ source import resolution ownership (2026-12-04)

`GuiCppExampleImport` now resolves a selected source against registered
topology examples, recognizes and registers imported examples, and validates
read-only DPsim source files. It returns a prepared read-only model without
mutating controller state. `GuiController` retains template registration,
document dirty-state changes, signals, and user-facing errors. The macOS
Release GUI build passed, along with `cpp-readonly-import`, `cpp-import-path`,
and `cpp-import-export` (3/3). Linux and Windows validation remain pending.

## C++ source export ownership (2026-12-04)

`GuiCppExampleExport` now handles read-only source copies, registered example
copies, network-to-C++ generation, atomic output, and optional integration into
the DPsim examples build. `GuiController` retains the output-selection,
registration notification, and user feedback workflow. The macOS Release GUI
build and `cpp-import-export` regression passed. Linux and Windows validation
remain pending.

## CIM archive import ownership (2026-12-04)

`GuiCimArchiveImport` now expands XML/RDF profiles from user-selected ZIP
archives and owns each temporary extraction directory while the existing CIM
reader and adapter consume those profiles. Error details and user guidance are
returned to the controller, which keeps the established import and mode-change
workflow. The macOS Release GUI build passed. A synthetic ZIP containing the
local `gui/data/demo-ieee9.xml` fixture completed `--verify-cim-import` across
PF, DP, and EMT; no `examples/cim/` files were edited or executed. Linux and
Windows validation remain pending.

## Asynchronous CIM import preparation (2026-12-04)

QML-initiated CIM imports now run archive expansion, RDF/XML parsing, and
network conversion in `GuiCimImportJob` on Qt's worker pool. The controller
reports import status and applies the returned value only if the case revision
is unchanged; existing synchronous entry points remain available to CLI and
integration callers. The macOS Release build passed, `dpsim-gui-cim-import`
passed, and the synthetic IEEE9 ZIP completed PF/DP/EMT verification through
the asynchronous entry point. The test used the local `gui/data` fixture and
did not edit or execute `examples/cim/`. Linux and Windows validation remain
pending.

## Asynchronous CIM export (2026-12-04)

The QML export action now snapshots the selected template/configuration and
calls the existing `DpsimCimExporter` on Qt's worker pool. Completion and
errors update the controller on the GUI thread; the menu shows the active
export state and prevents duplicate requests. Synchronous export remains for
CLI and integration callers. The macOS Release GUI build and
`dpsim-gui-cim-import` roundtrip verifier passed with both asynchronous CIM
import and export. Linux and Windows validation remain pending.

## Engineering-units verifier extraction (2026-12-04)

The `--verify-engineering-units` command now delegates its QML engineering
formatting, SI writeback, plot scaling, and benchmark parameter-editability
checks to `EngineeringUnitsVerifier`. The CLI flag, assertions, and output
remain unchanged. The macOS Release GUI build and focused CTest passed; Linux
and Windows validation remain pending.

## Project-persistence verifier extraction (2026-12-04)

The self-contained `--verify-project-persistence` scenario now lives in
`ProjectPersistenceVerifier`. Version migration, network/event/workspace
roundtrips, archived plot results, dirty-state handling, and malformed or
duplicate-ID rejection keep their existing assertions and command-line entry.
The macOS Release GUI build and focused CTest passed; Linux and Windows
validation remain pending.

## Asynchronous project save (2026-12-04)

QML Save and Save As actions now pass immutable project/workspace snapshots to
`GuiProjectStore::save` on Qt's worker pool, keeping result attachment
packaging and atomic file output off the GUI thread. Completion updates the
saved fingerprint to the exact snapshot, remembers the saved network, and
continues a pending new/open/close action only after success. A modal progress
dialog prevents conflicting document actions during the write. Existing
synchronous APIs remain for recovery and integration callers. The macOS
Release GUI build and project-persistence CTest passed; Linux and Windows
validation remain pending.

## Asynchronous project load (2026-12-04)

GUI Open actions now validate `.sim`/legacy data, decompress embedded results,
and materialize archived plot snapshots on Qt's worker pool. The controller
applies the prepared project on the GUI thread only if the active document
fingerprint and path still match the values captured at open start. The UI
shows a modal loading state and reports completion to pending document actions;
synchronous load remains for recovery and integration callers. The existing
project-persistence verifier exercises both asynchronous save and load. The
macOS Release GUI build and focused CTest passed; Linux and Windows validation
remain pending.

Recovery autosave now defers while asynchronous project save/load work is
active, preventing the timer from entering the synchronous attachment packager
or competing for project state. The focused project-persistence CTest exercises
the save/autosave overlap; the macOS Release build and test passed. Linux and
Windows validation remain pending.

## Asynchronous built-in CIM demos (2026-12-04)

The built-in IEEE9/39/118 menu actions now use the existing QtConcurrent CIM
import path. Demo descriptors and profile-hash-verified layout cache handling
live in `GuiCimDemoCatalog`, separate from `GuiController`. Cached layouts are
applied before configuration signals are released, preserving the single scene
update used by the former synchronous path. The QML loading overlay now follows
actual import completion instead of a fixed delay. Synchronous
`loadCimDemo` remains for integration callers. The macOS Release build and the
async layout-cache verifier passed; Linux and Windows validation remain
pending.

## Platform-aware C++ example build discovery (2026-12-04)

`GuiPaths::findDpsimBuildDirectory` no longer gives a macOS-named build tree
priority on every OS. It skips build directories explicitly named for another
platform and prefers the current target platform when several valid build
trees exist; generic `build` directories remain eligible. The selection logic
has a platform-parameterized path test so all three selection rules can be
checked on one host. The macOS Release GUI build and all 13 `GuiPathsTests`
passed, including all three selection rules. Native Linux and Windows builds
remain pending.

## Controller UI settings extraction (2026-12-04)

Canvas appearance persistence, symbol style, theme and logging preference
operations, and the QML-facing wrappers for shared component geometry now
live in `GuiControllerUiSettings.cpp`. The methods remain on the same
`GuiController` facade, so QML properties, signals and behavior are unchanged;
the new translation unit is a small first step toward keeping UI preference
work separate from document, simulation and interchange workflows. The
macOS Release GUI built, and the focused logging-settings and theme-consistency
CTests passed 2/2. Linux behavior is not rerun on this revision; Windows
validation remains pending.

## Controller results and workspace extraction (2026-12-04)

Plot-run snapshots, result CSV export, Plot Workspace CSV/image export, and
saved Plot Workspace layouts now live in `GuiControllerResults.cpp`. The
controller remains the QML-facing workflow owner for progress, status, error
reporting, and completion signals; workers still capture value snapshots and
publish results on the controller thread. macOS Release build validation
passed, along with focused CSV-export, project-persistence, and plot-workspace
checks (3/3). Linux and Windows validation remain pending.

## Controller project lifecycle extraction (2026-12-04)

Project save/load orchestration, asynchronous worker result snapshots,
autosave recovery, and recovery restore/discard now live in
`GuiControllerProject.cpp`. `GuiController` remains responsible for
controller-thread state changes and user-facing status/errors, while
`GuiProjectStore` continues to own the portable file format and atomic IO. The
macOS Release GUI built and the focused project-persistence check passed.
Linux and Windows validation remain pending.

## Controller interchange workflow extraction (2026-12-04)

C++ source import/export and integrated-source registration live in
`GuiControllerCppInterchange.cpp`; CIM profile import/export lives in
`GuiControllerCimInterchange.cpp`. Built-in demo entry points live in
`GuiControllerExamples.cpp` and use the shared CIM import path.
The QML-facing controller still owns operation state and applies completed
results on its thread; the existing C++/CIM services continue to own parsing,
mapping, and serialization. The auto-layout input signature is now a small
shared `GuiLayoutConfiguration` utility used by both layout and demo loading.
The macOS Release GUI built, and the C++ read-only import, import/export, and
source-path checks passed (3/3). No `examples/cim/` examples were run. Linux
and Windows validation remain pending.

## Controller simulation lifecycle extraction (2026-12-04)

Preflight, validation highlighting, run IDs and revisions, worker launch,
progress updates, and cancellation live in `GuiControllerSimulation.cpp`.
Stale-run rejection, validation-history updates, result publication, and
contextual failure reporting now live in `GuiControllerSimulationCompletion.cpp`.
The same controller API and worker/thread ownership remain in place. Model
identifiers used in diagnostics come from the shared `GuiModelIdentifiers`
helper. The macOS Release GUI built, and sequential-run, generated-EMT canvas,
and simulation-error-detail workflows pass. Linux and Windows validation
remain pending.

## Controller auto-layout extraction (2026-12-04)

Synchronous and asynchronous auto-layout orchestration, stale-request
coalescing, and imported-C++ layout application live in
`GuiControllerLayout.cpp`. Rendered bus/component orientation is isolated in
`GuiLayoutOrientation`; Graphviz computation still runs through
`DpsimTopologyLayout`, and async results are applied on the controller thread.
Shared layout configuration cleanup stays in `GuiLayoutConfiguration`. The
macOS Release GUI builds, and layout-persistence plus C++ import-path checks
pass (2/2). Linux and Windows validation remain pending.

## Controller canvas editing and topology preview split (2026-12-05)

Component properties, events, and bus/line/load/transformer edits remain in
`GuiControllerCanvas.cpp`; asynchronous C++ topology preview and cached-layout
application now live in `GuiControllerTopologyPreview.cpp`. ID allocation is
local to the edit module, while parameter and event policy continue to use
their existing shared services. The macOS Release GUI built, and the
C++ import-path and layout-persistence checks passed (2/2). Linux and Windows
validation remain pending.

## Controller document and model selection split (2026-12-05)

Project fingerprints, modified/saved state, and snapshot-based undo/redo remain
in `GuiControllerDocument.cpp`; mode/template transitions and blank/starter
model setup now live in `GuiControllerModel.cpp`. The startup controller retains
construction and service wiring; undo merge behavior and emitted state signals
are unchanged. The macOS Release GUI built, and the benchmark-switching,
project-persistence, and blank EMT canvas checks passed (3/3). Linux and Windows
validation remain pending.

## Controller parameter and event editing extraction (2026-12-04)

Scalar case values, component parameter queries and edits, batched component
edits, and configuration strings now live in `GuiControllerParameters.cpp`.
Scheduled canvas event create/update/remove operations and mechanical setpoint
capability checks now live in `GuiControllerEvents.cpp`. Both modules continue
to use the existing shared editor/policy services and preserve the same QML
facade, signals, logging, result invalidation, and undo behavior. The macOS
Release GUI build passed, as did focused canvas-settings, scheduled-event, and
undo/redo checks (3/3). Linux and Windows validation remain pending.

## Controller EMT component editing extraction (2026-12-04)

EMT canvas component creation, port connection, movement, deletion, duplication,
rotation, and power-flow role assignment now live in
`GuiControllerComponents.cpp`. Generic bus/line/load operations and native C++
topology preview remain in `GuiControllerCanvas.cpp`. The extraction preserves
the existing controller/QML API and shared component catalog, geometry, and
layout rules. The macOS Release GUI build passed; component-drop,
port-connection, and undo/redo checks passed (3/3). Linux and Windows
validation remain pending.

## Results dock presentation extraction (2026-12-04)

Compact result and signal selectors, plot presentation, CSV action, run
identity/status, and the activity log now live in `ResultsDock.qml`. The
component receives the existing controller facade and host window state, so
plot selection, persistence, theme, and layout behavior remain shared with the
main view. The macOS Release GUI build passed, along with the plot-render-cache
and plot-workspace checks (2/2). Linux and Windows validation remain pending.

## Shared application header extraction (2026-12-04)

The application header, menus, and simulation controls now live in
`ApplicationHeader.qml`. The host window continues to own the shared `Action`
objects and native shortcut hints; the header receives grouped action, dialog,
and shortcut-hint maps, keeping menu commands connected to those same actions.
The header's root remains the `ColumnLayout` child so its attached sizing is
effective. The macOS Release GUI build passed, along with menu-layout and theme
checks; the result-dock plot checks also passed after ensuring its
`SplitView` sizing remains on the component root (4/4 combined). Linux and
Windows validation remain pending.

## Interactive canvas view extraction (2026-12-04)

Canvas rendering, the diagram scene, tiled large-network paint layers, SVG bus
delegates, canvas-local search/zoom controls, and pointer/port interactions now
live in `NetworkCanvasView.qml`. The host window remains the shared owner of
application state and edit commands; stable aliases keep zoom, viewport
persistence, selection, render scheduling, and canvas inspection connected to
the existing workflows. The macOS Release GUI build passed. Component-drop,
port-connection, and layout/zoom stress checks passed (3/3). Linux and Windows
validation remain pending.

## Properties editor presentation extraction (2026-12-04)

The selected-component editor, shared parameter overview, canvas configuration
controls, and built-in case parameter controls now live in `PropertiesEditor.qml`.
The same host-owned selection and parameter projections feed the editor, and
the component remains the direct `SplitView` child so panel sizing and collapse
behavior are preserved. The macOS Release GUI build passed; canvas-settings,
power-flow-role, and undo/redo checks passed (3/3). Linux and Windows validation
remain pending.

## QML workflow ownership follow-up (2026-12-04)

`ProjectDialogs.qml` now owns project open/save/import/export file pickers,
save/load progress, unsaved-change decisions, and recovery presentation.
`Main.qml` retains document-action policy and pending document state, exposed
through explicit host operations. `ParameterTableState.qml` now owns parameter
overview row construction, filtering, sorting, selection, column sizing, and
bulk-edit validation. Root-level aliases preserve the serialized tab/search /
sort/selection state and the QML/C++ verifier surface while implementation
moves behind these components. `Main.qml` is now 3,216 lines (from 6,301 at
the audit baseline). The macOS Release GUI target builds, and the existing
IEEE118 parameter-overview verifier passes. This is a focused macOS check;
Linux and Windows validation for these new component boundaries remains
pending.

## Verification entrypoint extraction follow-up (2026-12-04)

The `--verify-cim-canvas` workflow, including imported topology/layout checks,
parameter overview readability, and PF result checks, now lives in
`CimCanvasVerifier.cpp` behind a small `run(root, controller, arguments)`
interface. `main.cpp` keeps the existing command-line dispatch and passes the
already loaded shared QML root and controller. The macOS Release target builds,
and `dpsim-gui-cim-parameter-overview-ieee118` passes after the move. This
reduces the entrypoint by roughly 630 lines without changing the verifier
coverage; other remaining verifier branches still need extraction, and Linux
and Windows validation remain pending.

## EMT simulation matrix verifier extraction (2026-12-05)

The `--verify-emt-simulation-matrix` workflow now lives in
`EmtSimulationMatrixVerifier.cpp`. Application startup retains the CLI flag
and delegates the workflow with the existing controller and QML engine. The
scenario definitions, editing, simulation, and result checks are unchanged.
The macOS Release GUI target builds, and the EMT simulation matrix CTest passes
(1/1). Linux and Windows validation remain pending.

## EMT canvas UI verifier extraction (2026-12-05)

The `--verify-emt3-canvas-ui` workflow now lives in
`Emt3CanvasUiVerifier.cpp`; `main.cpp` keeps the command dispatch and passes
the existing controller and QML engine. Fresh-start state, canvas editing,
parameters, events, logging, themes, and SSN construction checks retain their
prior coverage. The macOS Release GUI target builds, and the EMT canvas UI
CTest passes (1/1). Linux and Windows validation remain pending.

## Plot workspace state extraction follow-up (2026-12-04)

`PlotWorkspaceState.qml` now owns archived plot runs and snapshot loading,
signal pickers, tile signal/overlay/time-range state, saved plot layouts, and
chart synchronization. `Main.qml` preserves root aliases for serialized
project state, current QML callers, and existing verifier automation; it keeps
project-wide workspace serialization and window visibility/image-export
coordination. The macOS Release GUI target builds, and the existing
`dpsim-gui-plot-workspace` scenario passes after extraction. Linux and Windows
runtime/persistence validation remain pending.

## Properties editor state extraction follow-up (2026-12-04)

`PropertiesEditorState.qml` now owns selected component data lookup, parameter
row formatting/editability, component title lookup, and selected-value lookup.
`Main.qml` keeps compatibility functions for the editor and verifier callers;
selection and edit commands remain in the host, with parameter validation in the
controller. The macOS Release GUI target builds with the extracted QML type.
Linux and Windows builds and editor interaction validation remain pending.

## Plot result projection extraction follow-up (2026-12-04)

`PlotResultState.qml` now owns mode/metric series selection, unit and range
projection, and logged-signal list access. `Main.qml` retains compatibility
functions so the results dock and existing automation continue using the same
surface; result selection state remains host-owned. The macOS Release GUI target
builds, and `dpsim-gui-plot-workspace` passes (1/1). Linux and Windows build and
runtime validation remain pending.

## Canvas geometry state extraction follow-up (2026-12-04)

`CanvasGeometryState.qml` now owns one-terminal classification, component port
side selection, symbol dimensions, port offsets/positions, and rotation mapping.
`NetworkCanvasView.qml`, canvas hit testing, and editing continue using the same
host compatibility functions, so all three paths share one geometry policy.
The macOS Release GUI target builds; the existing component-port-connection and
layout/zoom-stress scenarios pass (2/2). Linux and Windows build and runtime
validation remain pending.

## Large-network connection rendering and drag recovery (2026-12-04)

The large-network canvas now caches route points as flat scene-coordinate arrays
with matching bounds, avoiding reconstruction of a coordinate object for every
route point on each repaint. The cache is invalidated when the controller
replaces the network configuration and rebuilt when scene dimensions change;
this also fixes the prior bounds cache's same-point-count stale-route case.

The `large-network-interactions` workflow then exposed a missing hit-area alias
left by the earlier `NetworkCanvasView.qml` extraction. The host still used the
moved hit area to map pointer coordinates, causing component dragging to fail.
An explicit component/host alias restores that interaction. The macOS Release
GUI builds, and `component-port-connection`, `large-network-interactions`, and
`layout-zoom-stress` pass (3/3). The stress scenario's profiled Canvas frame did
not include stored route points, so these checks do not establish a quantified
route-render speedup; route-heavy profiling remains pending. Linux and Windows
build/runtime validation remain pending.

## Canvas symbol policy extraction follow-up (2026-12-04)

`CanvasGeometryState.qml` now also owns model-to-artwork classification, source
and generator hints, oriented IEC asset selection, image dimensions, vertical
port orientation, and symbol tint. The bounded artwork cache moved with this
policy; `Main.qml` preserves host functions for canvas rendering and existing
callers. The macOS Release GUI builds, and symbol-assets, component-port-
connection, and large-network-interactions pass (3/3). Linux and Windows build
and runtime validation remain pending.

## Canvas selection and edit policy extraction follow-up (2026-12-04)

`CanvasSelectionState.qml` now owns bus/component selection projection, line
choices, editor-focus detection, selected-component lookup, and the eligibility
and controller commands for copy, duplicate, rotate, paste-at-view-center or a
chosen canvas position, and selected or context-menu component/bus deletion.
Selection values remain on the host window; existing action, menu, canvas, and
verifier entry points delegate into the state object. The macOS Release GUI
builds, and component-drop, undo-redo, and large-network-interactions pass
(3/3). Linux and Windows build and runtime validation remain pending.

## Project workspace persistence extraction follow-up (2026-12-04)

`ProjectWorkspaceState.qml` now owns the persisted GUI snapshot for panel
visibility, parameter-table selection, canvas viewport, archived plot runs,
and plot tiles. It also owns restoration and migration of pre-version-2 plot
asset references; `Main.qml` preserves its lifecycle functions and debounced
canvas-persistence timer. The macOS Release GUI builds, and the existing
`layout-persistence` and `plot-workspace` checks pass (2/2). Linux and Windows
build and runtime validation remain pending.

## Canvas connection interaction extraction follow-up (2026-12-04)

`CanvasConnectionState.qml` now owns bus/component port picking, pending wire
transitions/completion, post-edit connection checks, and large-network
connection hit testing. The regular and tiled canvas continue calling the same
host functions, which delegate to this one implementation and the existing
controller command. The focused connection and large-network checks passed
with the macOS Release build (2/2); Linux and Windows runtime validation
remain pending.

## Project document action extraction follow-up (2026-12-04)

`ProjectDocumentActionState.qml` now owns save-before-switch decisions,
pending-action dispatch, and the asynchronous kickoff for project, built-in,
C++ and CIM loads. The dialogs remain presentational and `Main.qml` keeps its
stable host entry points. The cancellation path also no longer refers to the
removed `templateBox`; the network library already derives its current marker
from controller state. The macOS Release GUI builds, and project-persistence,
C++ import/export, the general CIM importer, plus the local GUI IEEE9/39/118 CIM
fixtures pass (6/6). These fixtures are under `gui/data/`; `examples/cim/` was
not touched or run. Linux and Windows validation remain pending.

## Signed transformer phase-shift parameter fix (2026-12-04)

The transformer phase-shift field advertises a signed range, but the QML
precheck and native canvas parameter editor rejected every negative value.
Both validation paths now permit signed phaseShiftRad values while keeping
the nonnegative rules for other parameters. The existing network-validation
verifier checks that a negative phase shift survives controller editing and
canvas-to-network translation. The EMT translator still rejects nonzero phase
shifts explicitly because its current EMT transformer model cannot represent
them; PF/DP translation preserves the value. The macOS Release GUI rebuilt,
and the existing network-validator check passed with the signed propagation
case. Linux and Windows validation remain pending.

## Explicit component-parameter edit outcomes (2026-12-04)

`GuiController::setComponentValue` now returns whether the edit was accepted;
unchanged valid values still count as accepted, while unsupported keys,
invalid numbers, and invalid values return false and add a useful activity-log
message. The QML editor returns the controller's outcome and reports values
rejected by its display-range guard. The macOS Release build passed, along with
the existing network-validator and EMT canvas UI checks (2/2). Linux and
Windows validation remain pending.

## Scheduled event projection extraction follow-up (2026-12-04)

At this stage, `ScheduledEventsState.qml` owned event-support availability,
target discovery, allowed-parameter projection, labels, engineering units, and
display conversion. Target eligibility has since moved to shared
`CanvasEventEditor` policy so C++ event construction and QML use the same list;
the QML state still owns parameter labels and engineering-unit presentation.
`ScheduledEventsPopup.qml` and context-menu callers retain the same host
functions; controller edits and shared event execution policy are unchanged.
The macOS Release GUI builds, and `emt3-canvas-ui` plus
`inverter-setpoint-events` pass (2/2). Linux and Windows build and event runtime
validation remain pending.

## Shared application action and shortcut ownership (2026-12-04)

Application commands, native shortcut hints, and application-level zoom and
Backspace shortcuts now live in `ApplicationActions.qml`. The host exposes the
same action and hint aliases so the header, context menus, canvas, and existing
verifiers keep using one set of commands. The macOS Release GUI build passed;
layout-menu and large-network interaction/shortcut checks passed (2/2). Linux
and Windows validation remain pending.

## Network case parsing boundary (2026-12-04)

The editable-network input schema, SI conversions, defaults, and connectivity/
parameter/event validation now live in `DpsimNetworkCaseSpec`. The runner
consumes its validated `CaseSpec` snapshot for shared PF/DP/EMT preparation,
while solver-specific model assembly remains in `DpsimNetworkRunner.cpp`.
This establishes a clear shared-input boundary without merging domain-specific
solver behavior. The macOS Release GUI target builds, and the existing network
validator, sequential-run workflow, and inverter setpoint-event checks pass
(3/3). Linux and Windows validation remain pending.

## Controller component construction and action boundaries (2026-12-05)

Component creation and bus/port connection now live in
`GuiControllerComponentConstruction.cpp`; deletion, duplication, and power-
flow role changes live in `GuiControllerComponentActions.cpp`; movement and
rotation remain in `GuiControllerComponentLayout.cpp`. Sequential identifier
allocation is shared through `GuiModelIdentifiers`, preserving the existing
per-collection ID behavior. The macOS Release GUI builds, and component drop,
port connection, and undo/redo workflows pass (3/3). Linux and Windows
validation remain pending.

## Shared simulation result reader boundary (2026-12-04)

DPsim CSV interpretation, signal labeling, complex-value projection, EMT
rolling RMS calculation, finite-sample checks, and display decimation now live
in `DpsimNetworkResultReader`. `DpsimNetworkRunner.cpp` retains model assembly
and calls the reader after DP or EMT output is complete; PF/DP/EMT paths still
publish the same result-map fields. The macOS Release GUI target builds, and
the existing network-validator, sequential-runs, inverter-setpoint-events,
and IEEE9 EMT controller workflows pass (4/4). Linux and Windows validation
remain pending.

## External simulation process boundary (2026-12-05)

Generated EMT builds/runs and standalone C++ example execution were first
moved out of `SimulationAdapter` into `DpsimExternalSimulationRunner`; the
standalone example path has since moved to `DpsimCppExampleRunner` so each
service has a distinct responsibility. `SimulationAdapter` retains
network-source/domain dispatch. GUI entry points invoke these Qt process loops
through `QtConcurrent`; synchronous waiting is retained only inside worker
services and direct command-line verifier calls. Linux and Windows validation
remain pending.

## Editable-network run policy boundary (2026-12-05)

Dynamic-model support checks and run/event applicability validation now live
in `DpsimNetworkRunPolicy`, separated from PF/DP/EMT model assembly. The runner
still owns domain-specific solver construction and result mapping; validation
messages and dispatch order are preserved. Result paths under the application
data directory now use `QDir::filePath` rather than hand-built separators.
The macOS Release GUI target builds, and the existing EMT canvas, inverter
setpoint-event, network-validator, and sequential-run workflows pass (4/4).
Linux and Windows validation remain pending.

## Power-flow runner boundary and current-source count fix (2026-12-05)

Single-phase PF model assembly, execution, and result projection now live in
`DpsimNetworkPowerFlow`. DP/EMT initialization consumes the returned PF model
and generator map, while dynamic component assembly remains in
`DpsimNetworkRunner`. Bus lookup helpers now belong to the validated case
specification. During the extraction, a duplicated PF loop that added every
current source twice was removed; the existing SSN-RLC PF verifier now checks
that a 10 kW source changes slack power by 10 kW. The macOS Release GUI builds,
and the SSN-RLC PF, inverter setpoint-event, network-validator, and sequential-
run workflows pass (4/4). Linux and Windows validation remain pending.

## Three-phase DP runner boundary (2026-12-05)

The three-phase DP SSN component assembly, event wiring, logging, execution,
and result projection now live in `DpsimNetworkDpRunner`. The shared
`DpsimNetworkRunner` retains PF initialization and dispatch, then passes the
validated case and PF model to the DP service. The EMT extraction is recorded
below.

## Three-phase EMT runner boundary (2026-12-05)

The three-phase EMT SSN assembly, event wiring, logging, execution, and CSV
path production now live in `DpsimNetworkEmtRunner`. The shared
`DpsimNetworkRunner` owns PF initialization, dynamic timestep limits, DP/EMT
dispatch, and common result projection. The EMT runner receives the solved PF
model explicitly; its heavy EMT model headers no longer burden the orchestration
translation unit. The macOS Release GUI target builds, and the existing EMT
canvas, inverter setpoint-event, and sequential-run workflows pass (3/3).
Linux and Windows validation remain pending.

## Portable application data paths (2026-12-05)

IEEE9 power-flow and dynamic result/log paths now use `QDir::filePath` through
one shared results-directory helper. Single-instance identity construction
also uses Qt path composition instead of embedding a slash. Existing app-local
and app-data locations, filenames, and runtime behavior are preserved. The
macOS GUI target builds, and the focused single-instance and PF-role checks
pass (2/2). The installed app bundle was redeployed with Qt's macOS tooling,
its signature verifies, and its Cocoa power-flow-role smoke check passes.
Linux and Windows runtime validation remain pending.

## IEEE9 edit verifier and base-load dispatch (2026-12-05)

The `--verify-ieee9-edits` workflow now lives in `Ieee9EditsVerifier.cpp`,
leaving its CLI name and command behavior in `main.cpp`. It is registered as a
focused CTest and added to the platform smoke selection. Running the previously
unregistered workflow exposed that generic load handling intercepted built-in
IEEE9 base loads before their template-specific editor; those edits now reach
the IEEE9 base-component policy, while canvas and other network load edits keep
their existing path. The macOS Release GUI builds and `dpsim-gui-ieee9-edits`
passes (1/1). Linux and Windows runtime validation remain pending.

## Inverter event verifier extraction (2026-12-05)

The `--verify-inverter-setpoint-events` workflow now lives in
`InverterSetpointEventsVerifier.cpp`; `main.cpp` keeps the CLI dispatch and the
existing CTest registration. GFL/GFM event generation, plotted response checks,
and the benchmark-project target check are unchanged. The macOS Release GUI
builds, and `dpsim-gui-inverter-setpoint-events` passes (1/1). Linux and
Windows runtime validation remain pending.

## Shared local results-directory resolution (2026-12-05)

The IEEE9 and editable-network simulation paths now obtain the local results
folder from `GuiPaths::resultsDirectory()`. This keeps `AppLocalDataLocation`
selection and native path composition in one shared Qt path boundary while
preserving the existing `results` location. The macOS Release GUI and path
test target build; all 14 `GuiPathsTests` and the PF-role workflow pass.
Linux and Windows runtime validation remain pending.

## IEEE118 open workflow extraction (2026-12-05)

The `--verify-ieee118-open` canvas responsiveness and parameter-visibility
workflow now lives in `Ieee118OpenVerifier.cpp`; `main.cpp` keeps the existing
CLI dispatch and CTest registration. Its live QML visual-item lookup now uses
the shared `GuiQmlTestSupport` helper, which also serves the remaining
entrypoint verifiers. `main.cpp` is now 10,596 lines, down from 17,333 at the
initial audit. The macOS Release GUI builds, and `dpsim-gui-ieee118-open` passes
(1/1). Linux and Windows runtime validation remain pending.

## Layout persistence workflow extraction (2026-12-05)

The `--verify-layout-persistence` workflow now lives in
`LayoutPersistenceVerifier.cpp`; `main.cpp` keeps the CLI dispatch. It checks
auto-layout save/reopen for the built-in IEEE9 template and imported IEEE9,
IEEE39, and IEEE118 profiles, including equipment positions, routes, canvas
dimensions, and bus coordinates. No files under `examples/cim/` are involved.
The macOS Release GUI builds and `dpsim-gui-layout-persistence` passes (1/1).
Linux and Windows runtime validation remain pending.

## Recovery snapshot workflow extraction (2026-12-05)

The `--verify-recovery-snapshot` workflow now lives in
`RecoverySnapshotVerifier.cpp`; `main.cpp` keeps the CLI dispatch. Its existing
coverage of draft autosave, startup recovery decisions, restore-as-unsaved, and
discard behavior is registered as `dpsim-gui-recovery-snapshot` and included
in the platform smoke selection. The macOS Release GUI builds, and the focused
layout-persistence and recovery-snapshot workflows pass (2/2). Linux and
Windows runtime validation remain pending.

## Canvas component parameter editing boundary (2026-12-05)

Blank Canvas component parameter validation and updates now live in
`CanvasComponentParameterEditor`; the general `ComponentParameterEditor`
delegates canvas-owned component edits to it while retaining built-in and CIM
policies. Supported keys, numeric checks, transformer-ratio derivation, and
edit messages are preserved. The macOS Release GUI builds and the Blank Canvas
integration workflow passes. Linux and Windows validation remain pending.

## CIM transformer parameter editing boundary (2026-12-05)

CIM transformer validation, cross-field checks, and configuration updates now
live in `CimTransformerParameterEditor`; `ComponentParameterEditor` dispatches
CIM transformer edits there while retaining generic and built-in rules. The
macOS Release GUI builds and the IEEE118 CIM parameter-overview workflow passes.
Linux and Windows validation remain pending.

## IEEE9 base-component editing boundary (2026-12-05)

The built-in IEEE9 base-component edit policy now lives in
`Ieee9BaseComponentParameterEditor`; `ComponentParameterEditor` dispatches
only IDs present in the IEEE9 base-component collection, leaving editable extra
loads, lines, and transformers on their existing generic path. The macOS
Release GUI builds and `dpsim-gui-ieee9-edits` passes. Linux and Windows
validation remain pending.

## Imported CIM P/Q editing parity (2026-12-05)

The properties editor now exposes imported CIM non-slack generator active power,
reactive power, rating, and voltage values, alongside supported load P/Q fields.
Negative reactive-power values are accepted by the shared editable-network
policy and its editors; the UI no longer duplicates source-specific numeric
ranges, leaving validation in the C++ editing boundary. The IEEE118 CIM canvas
workflow edits load and generator reactive power through the QML editor and
confirms both values reach `GuiNetworkCase::CaseSpec`; transformer ratio and PF
checks remain in the same workflow. The macOS Release GUI builds and
`dpsim-gui-cim-parameter-overview-ieee118` passes. Linux and Windows validation
remain pending; `examples/cim/` remains untouched and unexecuted.

## Canvas parameter validation and verifier delegate lifetime (2026-12-05)

The shared Canvas component editor now rejects zero inductance for physical
and SSN inductors, and zero capacitance for physical and SSN capacitors. The
offscreen EMT canvas workflow had exposed that zero inductance was incorrectly
accepted; it also exposed a verifier use-after-destruction when editing caused
the parameter-table cell delegate to be replaced. The verifier now reacquires
the cell and editor after state changes. The macOS Release target builds, and
the EMT canvas, IEEE9 edit, and IEEE118 CIM parameter-overview workflows pass
(3/3). Linux and Windows validation and direct visual review remain pending;
`examples/cim/` remains untouched and unexecuted.

## Controller component layout boundary (2026-12-05)

Source-aware component movement and quarter-turn rotation now live in
`GuiControllerComponentLayout.cpp`, separate from component creation,
connection, and deletion policy. Blank Canvas model orientation, imported C++
topology layout state, and built-in/CIM diagram overrides retain their prior
storage and save behavior. The macOS Release GUI builds; benchmark switching,
Blank Canvas component interactions, and C++ import-path workflows pass
(3/3). Linux and Windows validation remain pending.

## Simulation completion boundary (2026-12-05)

Simulation preflight and async worker launch stay in
`GuiControllerSimulation.cpp`; stale-run rejection, result publication,
validation history updates, generated-EMT and standalone-C++ completion
messages, and contextual failure reporting now live in
`GuiControllerSimulationCompletion.cpp`. The QML-facing controller API,
worker ownership, progress sampling, cancellation, and result semantics remain
unchanged. The macOS Release build and generated-EMT canvas, sequential-run,
and simulation-error-detail workflows pass (3/3). Linux and Windows validation
remain pending.

## Simulation command dispatcher extraction (2026-12-05)

The simulation-related early command paths in `main()` now route through
`GuiSimulationCommandDispatcher`. This moves the project, recovery,
network-validation, undo/redo, model-policy, and simulation diagnostics command
group into a dedicated translation unit while preserving argument order,
return values, and the optional QML test build guards. The macOS Release build
and four focused command workflows pass (4/4). `main.cpp` still contains other
command groups and inline QML verifications; Linux and Windows validation
remain pending.

## Standalone run-case command boundary (2026-12-05)

The `--run-case` CLI path now delegates argument parsing, timed cancellation,
`DpsimSimulationAdapter` execution, and result summaries to
`GuiRunCaseCommand`. It keeps its original command syntax, simulation backend,
output fields, and exit behavior. The macOS Release target builds, and a real
IEEE9 PF run through the extracted command returned the expected bus results.
Linux and Windows validation remain pending.

## C++ example command boundary (2026-12-05)

Registered-example listing, native topology preview, and layout/plot
verification now live in `GuiCppExampleCommandDispatcher`. Preview success now
depends on renderable topology and orthogonal routed connections; identifying
a synchronous generator is informational because valid C++ examples may not
contain one. The README layout/plot workflow now obtains SVG-independent
rendered topology through the preview path instead of expecting simulation
results to contain a topology SVG. The macOS Release build passes, as do the
documented generator-free EMT topology preview, a generator-containing DP
topology preview, and the DP layout/plot workflow (2 buses, 4 routes, 8
signals). Linux and Windows validation remain pending.

## Topology SVG parsing boundary (2026-12-05)

Rendered Graphviz SVG decoding now lives in `DpsimTopologySvgParser`, which
owns node centers, component tooltips and edge-route parsing. The topology
layout service consumes those parsed values and retains layout normalization,
domain classification and route placement. This keeps renderer text-format
handling out of the layout algorithm without changing the existing preview or
import behavior. The macOS Release build passed; the focused C++ layout/plots
check passed with 2 buses, 4 routes and 8 signals, and the C++ import-path check
passed with rotation and `.sim` save/load. Linux and Windows validation remain
pending.

## Imported CIM simulation verifier boundary (2026-12-05)

The integrated `--verify-cim-run` and legacy `--verify-cim-emt` workflows now
live in `CimSimulationVerifier`, with `GuiController`, `QQmlApplicationEngine`,
and the original argument list passed from the application entrypoint. This
removes roughly 1,600 lines of simulation, results, plot, and persistence
verification logic from `main.cpp` while preserving the existing command and
result contracts. The macOS Release target builds, and focused IEEE9 DP/EMT
PF-initialization checks pass (2/2). Linux and Windows execution remain
pending.

## Test-disabled GUI build boundary (2026-12-05)

The symbol-assets CLI verifier previously called `QTest::qWait()` outside its
`DPSIM_GUI_ENABLE_QML_TESTS` guard, making the regular GUI target depend on a
Qt Test symbol when tests were disabled. It now uses a timer-driven event loop,
which retains event processing without requiring Qt Test. A syntax-only compile
of `main.cpp` with the test define removed passes; the macOS Release target and
focused `dpsim-gui-symbol-assets` verifier also pass.

## SVG asset verifier boundary (2026-12-05)

The legacy and oriented electrical SVG checks, tint validation, and live QML
asset inspection now live in `GuiSymbolAssetsVerifier`; `main.cpp` keeps the
existing `--verify-symbol-assets` dispatch. The verifier retains test-only
interactive inspection under `DPSIM_GUI_ENABLE_QML_TESTS`, while its remaining
asset checks compile without Qt Test. The macOS Release target builds, the
focused verifier passes (1/1), and syntax-only checks of the entrypoint and
verifier without the test define pass.

## Native EMT canvas verifier boundary (2026-12-05)

The focused `--verify-inprocess-emt-canvas` workflow now lives in
`InProcessEmtCanvasVerifier`, leaving `main.cpp` to route the existing command.
The scenario still covers native PF/DP/EMT canvas execution, logging-option
combinations, load events, generated-run progress when available, and
unsupported-model diagnostics. The macOS Release target builds and the direct
focused verifier passes. Linux and Windows execution remain pending.

## C++ topology preview runner boundary (2026-12-05)

Standalone C++ topology preview setup, execution, cancellation, SVG
stabilization, and topology parsing now live in `DpsimCppExamplePreviewRunner`.
`DpsimCppExampleRunner` retains catalog resolution, optional target builds, and
the full authored simulation path. Both paths use the shared Qt process-control
adapter. The macOS Release build and C++ read-only import/path checks pass
(2/2); Linux and Windows validation remain pending.

## Shared DP/EMT setpoint event scheduling (2026-12-05)

`DpsimNetworkEventScheduling` now owns named component lookup and callback
construction for scheduled converter P/Q and synchronous-generator mechanical
power references. DP and EMT retain their model-specific converter lists and
setter APIs, while both use the same timing, target matching, and value capture
path. The macOS Release GUI builds and the focused DP/EMT GFM event verifier
passes. Linux and Windows validation remain pending.

## Source-free Canvas voltage reference (2026-12-05)

Blank Canvas PF/DP translation now chooses a registered SSN synchronous
generator or grid-forming inverter as the reference when the canvas has no
network injection. The shared dynamic-run policy verifies that the reference
matches a connected generator with a registered three-phase SSN model, and the
PF model assigns that generator the voltage-reference bus role. A focused
macOS canvas smoke exercises PF, DP, and EMT on two-bus synchronous-generator
and grid-forming inverter cases without a network injection. The generated
EMT path retains a separate eligible-model list, including its transient-
stability generators and existing voltage-forming PF slack coverage. The
Release GUI builds, and the canvas multidomain and generated EMT ground/source
smokes pass (2/2); Linux and Windows runtime validation remain pending.

## Bounded network result summaries (2026-12-05)

The network CSV reader already reduced plot traces to preserve first/last and
per-bucket extrema, but the result object also retained full time, voltage,
current, power, and frequency arrays. Those summary arrays now retain at most
2,000 evenly spaced samples. The raw simulation CSV and its full sample count
remain available through `rawDataSources`, `sampleCount`, and `rawSampleCount`.
The macOS GUI build and focused canvas multidomain smoke pass; Linux and
Windows runtime validation remain pending.

The focused CSV sampling verifier now also generates a 10,000-row network
fixture and confirms that all six convenience arrays remain aligned and capped
at 2,000 samples while preserving the first and last time values and the full
raw sample count.

## Plot Workspace verifier boundary (2026-12-05)

The 748-line `--verify-plot-workspace` scenario now lives in
`PlotWorkspaceVerifier`; `main.cpp` retains the established command routing.
The scenario still verifies sequential runs, stable run comparison assignments,
asynchronous archived-result loading, workspace image and data exports, saved
layout restoration, and independent/synchronized plot zoom. The macOS Release
target builds and the focused verifier passes. Linux and Windows validation
remain pending.

## Power-flow role verifier boundary (2026-12-05)

The focused power-flow context-menu workflow now lives in
`PowerFlowRolesVerifier`, while `main.cpp` retains its existing command route.
It continues to verify PQ/PV/VD role actions, generator voltage anchoring
without network injection, and the port geometry and artwork after component
rotation. The macOS Release target builds and the focused verifier passes;
Linux and Windows validation remain pending.

## Cross-platform process-tree cancellation (2026-12-05)

`GuiProcessControl` now creates an isolated session/process group for managed
Unix children and stops that group during cancellation. On Windows, the same
small adapter requests graceful and forced tree termination through
`taskkill /T`. Generated EMT and C++ example build/run entry points prepare
their managed processes before launch. The focused process-control test starts
a descendant and confirms it cannot outlive cancellation of its parent. The
macOS Release target and CTest pass; Linux and Windows execution remain pending
the platform CI workflow. Platform-specific termination mechanisms stay
isolated in this adapter.

## Canvas settings verifier boundary (2026-12-05)

The canvas display settings verifier now lives in `CanvasSettingsVerifier`;
`main.cpp` keeps the existing `--verify-canvas-settings` route. Persistence and
scale-clamping behavior are unchanged. The macOS Release target builds and the
focused CTest passes; Linux and Windows validation remain pending.

## Saved-project rerun verifier boundary (2026-12-05)

The fresh-process `.sim` load, pending layout wait, simulation rerun, and JSON
result write now live in `GuiSimRerunVerifier`. The caller still uses the same
`--verify-sim-rerun <project> <results>` arguments and the controller retains
document and run lifecycle ownership. The macOS Release target builds; the
IEEE9 CIM DP PF-initialization test passes through this subprocess path. Linux
and Windows validation remain pending.

## Shared canvas toolbar boundary (2026-12-05)

The network-source title, auto-layout action, search field, zoom controls, and
platform shortcut labels now live in `CanvasToolbar`. `NetworkCanvasView`
retains scene ownership and exposes the same search-field alias; the toolbar
continues to call shared host actions across Blank Canvas, built-in, imported
C++, and CIM-backed networks. The macOS Release target builds, and focused
source-interaction plus large-network layout/zoom checks pass (5/5). Linux and
Windows validation remain pending.

## EMT canvas property editor boundary (2026-12-05)

`PropertiesEditor` delegates EMT component-specific parameter controls to
`EmtCanvasProperties`, which composes focused editors for sources, synchronous
machines, transformers, branches and loads, converters, and passive elements.
Shared selected-component context and surrounding source/model properties
remain in the parent editor. A key-reference comparison preserved all 72
parameter read/write references. The macOS Release target builds, and focused
component-drop, EMT Canvas UI, and multidomain smoke checks pass (3/3). Linux
and Windows validation remain pending.

## International zoom shortcut coverage (2026-12-05)

The focused large-network interaction verifier now checks the shared zoom
filter with plus/equal, shifted underscore, and keypad add/subtract key codes.
It asserts each event applies exactly one zoom step and confirms text-editor
focus still suppresses zoom. The macOS Release target builds and the focused
CTest passes. These synthetic key events do not replace native keyboard
validation on Linux and Windows, which remains pending.

## Windows process cancellation result handling (2026-12-05)

The Windows process-control adapter now records the result of both graceful
and forced `taskkill /T` requests, falls back to stopping the managed root
process if the utility is unavailable, and reports cancellation failure when
the root exits but process-tree termination was not confirmed. Each utility
wait is bounded by its caller-provided timeout; the focused process-tree CTest
allows 30 seconds for slower CI hosts. The shared macOS Release target builds
and the focused process-control CTest passes; native Windows behavior remains
pending Windows CI.

## Cross-platform layout stress resource reporting (2026-12-05)

CPU and resident-memory sampling now lives behind `GuiPlatformMetrics`. Linux
uses `/proc` and `getrusage`, macOS uses Mach task information and `getrusage`,
and Windows uses the current-process memory and time APIs. The layout/zoom
stress workflow remains shared and now requires usable metrics before and
after each fixture. Its verbose macOS run emitted RSS and CPU values across
IEEE9, IEEE39, and IEEE118, and the focused CTest passes with the assertions
enabled. Linux and Windows native reporting remain pending their CI runs.

## Cross-platform CI functional coverage (2026-12-05)

The platform parity workflow now runs all 76 registered `dpsim-gui-*` CTests.
It also builds each standalone test executable registered in CMake, and the
separate macOS/Windows-only smoke step was removed because its scenarios are
included in the shared run. The six standalone targets previously omitted
from CI build and pass on macOS (6/6). A read-only audit of all registered CTest
commands found no reference to `examples/cim/`; no CIM example files were
accessed. Native Linux and Windows CI results remain pending.

The workflow also runs `--verify-theme-consistency` and an IEEE9 PF simulation
from the installed macOS `.app` executable. This covers bundle-relative assets
and deployed Qt runtime loading in addition to the shared build-tree CTests.
The change is reviewed locally; hosted macOS execution remains pending.

## IEEE9 legacy runner cleanup (2026-12-05)

The unused conventional IEEE9 DP/EMT network assembly was removed from
`DpsimPowerFlow.cpp`; that source now contains only the live PF implementation.
`DpsimIeee9Runner.cpp` owns the explicit rejection boundary until IEEE9 is
migrated to registered SSN models. The GUI continues to open Blank Canvas, and
selecting the IEEE9 template selects PF. The domain-policy verifier is
registered as a focused CTest. The macOS Release build and that CTest pass;
Linux and Windows validation remain pending.

## Standard-network component delegate boundary (2026-12-05)

The regular-network component block, terminal markers, connection hit targets,
drag preview/commit, selection, and context actions now live in
`NetworkComponentDelegate.qml`. `NetworkCanvasView` supplies the existing host
and controller policies, preserving the shared edit behavior. The macOS Release
build and component-drop, port-connection/rotation, and large-network
interaction checks pass (3/3). Linux and Windows runtime validation remain
pending.

## Standard-network bus delegate boundary (2026-12-05)

The regular-network bus visuals, port markers and hit areas, drag preview and
commit, bus selection, wiring, and context-menu action now live in
`NetworkBusDelegate.qml`. The parent view supplies its shared host and
controller, preserving the existing model and edit policy. The macOS Release
build and component-drop, port-connection/rotation, and large-network
interaction checks pass (3/3). Linux and Windows validation remain pending.

## Large-network SVG delegate boundary (2026-12-05)

The viewport-culled bus and component SVG loaders now live in
`LargeNetworkBusSymbolDelegate.qml` and
`LargeNetworkComponentSymbolDelegate.qml`. They retain the existing scale
threshold, visible-bounds checks, synchronous loading, orientation policy, port
markers, and labels. The macOS Release build and symbol-assets,
large-network-interactions, and layout-zoom-stress checks pass (3/3). Linux and
Windows runtime validation remain pending.

## Topology backbone layout boundary (2026-12-05)

The bus graph's deterministic two-core extraction, simple-cycle placement,
meshed-core refinement handoff, and radial-branch placement now live in
`DpsimTopologyBackboneLayout`. `DpsimTopologyGridLayout` calls this module and
continues with bus orientation, collision resolution, component placement, and
connection routing. The macOS Release target builds; layout persistence and
IEEE118 layout/zoom stress pass (2/2). Linux and Windows validation remain
pending.

## Topology bus layout boundary (2026-12-05)

Busbar footprint geometry, orientation derivation, and deterministic overlap
and spacing resolution now live in `DpsimTopologyBusLayout`. The main topology
layout consumes the resulting bus positions and rotations as it places
components and routes connections. The macOS Release target builds, and layout
persistence plus IEEE118 layout/zoom stress pass (2/2). Linux and Windows
validation remain pending.

## Topology symbol geometry boundary (2026-12-05)

Component symbol and label bounds, terminal anchor placement, occupied
footprints, and axis-aligned segment collision checks now live in
`DpsimTopologySymbolGeometry`. Topology orchestration asks this module for the
component collision geometry used during placement and route validation. The
macOS Release target builds, and layout persistence plus IEEE118 layout/zoom
stress pass (2/2). Linux and Windows validation remain pending.

## Topology component placement boundary (2026-12-05)

Component collision resolution, terminal-corridor reservation, and the
deterministic grid search now live in `DpsimTopologyComponentPlacement`. The
topology orchestration uses the resolved positions to build route obstacles
and apply the existing layout invariants. The macOS Release target builds, and
layout persistence plus IEEE118 layout/zoom stress pass (2/2). Linux and
Windows validation remain pending.

## Topology layout finalization boundary (2026-12-05)

Final grid alignment, bus/component clearance, orthogonal route and obstacle
checks, canvas bounds, and normalization of positions/routes/port assignments
now live in `DpsimTopologyLayoutFinalizer`. The topology coordinator hands the
resolved geometry to this final stage. The macOS Release target builds, and
layout persistence plus IEEE118 layout/zoom stress pass (2/2). Linux and
Windows validation remain pending.

## Topology connection-routing boundary (2026-12-05)

Route obstacle generation and rasterization, port selection, PiLine terminal
pairing, orthogonal path search, and route connectivity checks now live in
`DpsimTopologyConnectionRouting`. It returns route geometry and blocked route
cells to the finalizer. The macOS Release target builds, and layout persistence
plus IEEE118 layout/zoom stress pass (2/2). Linux and Windows validation remain
pending.

## QML verifier command boundary (2026-12-05)

The post-startup command branches for GUI and QML verification now live in
`GuiQmlVerificationDispatcher`, which receives the controller, loaded engine,
and argument list. Application startup remains in `main.cpp`, which invokes
the dispatcher after QML creation and continues normal event-loop setup when
no verifier command matches. The macOS Release target builds, and layout-menu
plus light/dark brand-icon commands pass (2/2). Linux and Windows validation
remain pending.

## Result signal-naming boundary (2026-12-05)

Bus/component display names and human-readable solver-signal labels now live in
`DpsimNetworkSignalNaming`. `DpsimNetworkResultReader` retains CSV parsing,
streaming, bounded signal sampling, and aggregation. The macOS Release target
builds, and focused plot-workspace plus EMT simulation/result checks pass
(2/2). Linux and Windows validation remain pending.

## Network case validation boundary (2026-12-05)

Configuration decoding remains in `DpsimNetworkCaseSpec`; network-size limits,
electrical parameter constraints, topology connectivity, source rules, and
scheduled-event validation now live in `DpsimNetworkCaseValidation`. Parsing
invokes validation before returning a runnable case. The macOS Release target
builds, and focused network-validator plus EMT simulation/result checks pass
(2/2). Linux and Windows validation remain pending.

## Imported CIM grid-source editing (2026-12-05)

The imported source block now exposes source voltage and source resistance in
the Properties panel. Edits update the same configuration values consumed by
the shared `DpsimNetworkCaseSpec` used for PF, DP, and EMT setup. The CIM canvas
workflow verifies both fields against the parsed case for the bundled IEEE9,
IEEE39, and IEEE118 profiles, then restores the original values before its
simulation checks. The macOS Release target builds and the three focused CIM
canvas CTests pass; Linux and Windows validation remain pending.

## Safe origin synchronization (2026-12-05)

Verified that `origin` points to `matthiasmees/dpsim`, then fetched and pruned
its refs. `codex/gui-mvp` remains on `94e5f22` and is 188 commits ahead, zero
behind `origin/codex/gui-mvp`; no fast-forward or integration was needed.
Existing uncommitted changes were preserved.

## Controller layout dependency boundary (2026-12-05)

`GuiController` no longer owns a stateless `DpsimTopologyLayout` instance; the
layout coordinator creates the renderer locally for synchronous work and
captures a local renderer for its asynchronous worker. The controller header
also no longer includes topology-layout and EMT catalog implementation
headers, and the EMT catalog property getter is defined out of line. The
macOS Release target builds and the focused layout-persistence CTest passes.
Linux and Windows validation remain pending.

## Controller component-orientation boundary (2026-12-05)

`GuiController::rotateComponent` now lives in
`GuiControllerComponentOrientation.cpp`, separate from component movement and
layout. Its existing storage behavior is preserved for editable Blank Canvas
components, visual-only rotation of imported C++ topology, and diagram
overrides for built-in and imported CIM networks. The macOS Release target
builds, and focused Blank Canvas, built-in, imported C++, and CIM rotation plus
project-persistence checks pass (6/6). Linux and Windows validation remain
pending.

## Canvas grid presentation boundary (2026-12-05)

Viewport-aware grid drawing and the tiled-view scene origin now live in
`CanvasGrid.qml`, with the scene, viewport, and host window passed through
explicit properties. `NetworkCanvasView` composes the grid and binds network
painting to the same tiled-view state, avoiding duplicate origin calculations.
The macOS Release target builds and the focused layout/zoom stress workflow
passes. Linux and Windows validation remain pending.

## Cross-platform CSV result discovery (2026-12-05)

Time-series CSV discovery now sorts files by normalized relative path before
reading them and recognizes `.csv` extensions case-insensitively. This removes
filesystem enumeration order from signal ordering and makes uppercase CSV
outputs visible on case-sensitive filesystems. The macOS Release target and
focused reader CTest pass; Linux and Windows validation remain pending.

## Streaming time-series CSV sampling (2026-12-05)

The GUI time-series reader now counts valid rows in a first pass, then reads
the file again while retaining only the same endpoints and per-bucket extrema
used by the existing decimator. Raw CSV files remain attached at full
resolution; plot-time memory is bounded by the display sample limit times the
number of signals instead of growing with every solver row. The focused reader
CTest compares large-file samples, times, complex magnitudes, and source counts
against the batch decimator and passes on macOS. The extra pass trades some
read time for lower peak memory; Linux and Windows validation remain pending.

## Simulation error dialog boundary (2026-12-05)

The expandable simulation error presentation now lives in
`SimulationErrorDialog.qml`. The host passes the controller and theme-bearing
window explicitly, while `Main.qml` continues to decide when an error opens.
The macOS Release target builds and the existing EMT canvas UI verifier passes,
including its technical-details and activity-log assertions. Linux and Windows
validation remain pending.

## Bulk parameter dialog boundary (2026-12-05)

The bulk parameter form and unit-aware preview now live in
`ParameterBulkEditDialog.qml`. The host continues to own selected-row queries,
preview conversions, validation, and the apply operation; the dialog receives
the host explicitly and keeps its existing UI object names. The macOS Release
target builds and the EMT canvas UI verifier passes its selection, preview,
invalid-edit, and apply assertions. Linux and Windows validation remain
pending.

## C++ export options boundary (2026-12-05)

The standalone-versus-integrated C++ export options, checkout path display, and
source-folder picker now live in `CppExportOptionsDialog.qml`. The host remains
responsible for export state and project save destination. The existing EMT
canvas UI verifier now opens the extracted dialog and checks that integration
controls appear only in integrated mode; the macOS Release build and focused
verifier pass. Linux and Windows validation remain pending.

## Lazy built-in network configuration (2026-12-05)

`GuiController` no longer assembles the editable two-bus defaults and IEEE9
layout/base-component configuration before immediately switching to Blank
Canvas. `GuiDefaultNetworkConfiguration` builds the two-bus preset when that
template is selected and caches IEEE9 data only on first IEEE9 selection. The
unused duplicate IEEE9 bus coordinates were also removed from `Main.qml`, so
the QML host no longer retains a second copy of the layout. The macOS Release
target, EMT canvas UI verifier, layout stress, and project persistence checks
pass across startup and built-in network workflows. This removes unneeded
startup construction; no timing improvement is claimed without a controlled
measurement. Linux and Windows validation remain pending.

## Shared canvas middle-button pan (2026-12-05)

Middle-button panning now lives in the reusable `CanvasPanHandler.qml`, which
`NetworkCanvasView` composes over its shared `Flickable` viewport. It also works
on large canvases where item-drag hit testing captures left-button gestures.
The large-network interaction check verifies panning on the imported IEEE118
CIM canvas alongside component movement and zoom, and also checks IEEE39;
`cpp-import-path` checks the same gesture on an imported C++ topology, and
`component-drop` checks it on the Blank Canvas starter. The macOS Release target
builds and all three focused CTests pass; Linux and Windows validation remain
pending.

## Large-network interaction boundary (2026-12-05)

The large-network canvas hit area now lives in
`CanvasLargeNetworkInteraction.qml`. It receives the host window, controller,
and network canvas through explicit properties; its selection, drag
preview/commit, and context-menu behavior remain unchanged. The macOS Release
target builds, and component-drop, large-network-interactions, and C++
import-path checks pass (3/3). Linux and Windows validation remain pending.

## C++ result project round-trip (2026-12-05)

The `cpp-layout-plots` verifier now runs the authored C++ IEEE9 PF example,
checks plotted voltage/current signals and per-signal time axes, and saves then
reopens a project containing the run. The restored plot snapshot preserves all
sampled signals and materializes both full-resolution CSV sources from the
portable project attachments. The focused macOS run passes; broader C++
example/domain, Linux, and Windows validation remain pending.

## C++ canvas source overlays (2026-12-05)

The generic C++ example's empty-topology message and the imported source's
read-only view now live in `CanvasSourceOverlays.qml`. The component takes its
host window and canvas as explicit inputs and retains the former visibility,
stacking, and source-view object-name behavior. The macOS Release target builds,
and `cpp-readonly-import` plus `cpp-import-path` pass (2/2). Linux and Windows
validation remain pending.

## Shared palette drag labels (2026-12-05)

The canvas drag preview now gets component names from the same registered
palette entries used by the component panel, rather than a second hard-coded
QML map. Bus remains an explicit special case because it is not part of the
registered component catalog. The macOS Release build and component-drop plus
EMT canvas UI checks pass (2/2). Linux and Windows validation remain pending.

## Canvas state-space inverter events (2026-12-05)

The canvas adapter now represents the three-phase state-space VSI as a PQ
generator for power-flow initialization while retaining filter-reference P/Q
in its model parameters. The DP and EMT runners instantiate the registered
state-space models and apply scheduled active/reactive setpoint changes through
their reference setters. Network validation and event editing share the same
converter setpoint capability check. The macOS build and focused network
validator plus multi-domain canvas smoke pass; Linux and Windows validation
remain pending. Broader parameter and long-run stability sweeps remain open.

## C++ layout dirty-state persistence (2026-12-05)

C++ imported topology snapshots serve as runtime previews until the user edits
layout. Moving or rotating a component/bus and applying auto-layout now marks
the topology as persistent project state. The project fingerprint includes that
layout after an edit while filtering the internal marker and excluding an
untouched preview. Focused macOS project-document and C++ import-path checks
pass, including rotation dirty-state and project round-trip behavior. Linux and
Windows validation remain pending.

## Plot render-data boundary (2026-12-05)

`PlotRenderData.js` now owns pixel-envelope sampling and common axis tick/step
formatting. `ResultPlot.qml` keeps its Canvas drawing and pointer interactions,
while delegating the reusable data calculations. The macOS Release GUI build
and focused `plot-workspace` check pass. Linux and Windows validation remain
pending.

## Seeded topology layout fast path (2026-12-05)

The Graphviz topology seed is now generated only for unseeded input. When all
buses and equipment already have saved positions, the layout pipeline uses
those positions and avoids constructing Graphviz output that it would discard.
macOS layout-persistence, C++ import-path, and layout/zoom stress CTests pass.
The offscreen IEEE118 stress workflow remained about 6.7 seconds, so no overall
IEEE118 speedup is claimed. Direct visible mouse validation and Linux/Windows
runs remain pending.

## Plot range-cache separation (2026-12-05)

`ResultPlot.qml` now separates full-series range and engineering-unit
calculation from viewport envelope generation. Data/overlay/unit changes
recalculate the range; zoom, pan, and width changes update the visible envelope
without rescanning all values for an unchanged Y range. The 100,000-point
plot-cache verifier checks range-cache stability during zoom, and both it and
the plot-workspace CTest pass on the macOS Release build. Linux and Windows
validation remain pending.

## Indexed large-plot extrema (2026-12-05)

Large plot series now build a compact block/segment-tree extrema index when
values or overlays change. Viewport envelopes query exact per-bucket minima and
maxima from that index and scan only partial block edges, reducing repeated
work during zoom and pan while preserving isolated peaks and troughs. The
100,000-point verifier checks full-range and zoomed extrema, a narrow overlay
peak, and range-cache stability. Plot-cache and plot-workspace checks pass on
the macOS Release build; Linux and Windows validation remain pending.

## Activity log state ownership (2026-12-06)

`GuiController` had kept the same activity messages in both `m_logs` and
`m_logEntries`, then trimmed the lists independently. Structured log entries
are now the sole retained state, and the legacy `logs` property is projected
from those entries when requested. This preserves current ordering and
compatibility while eliminating duplicate retained message strings and the
risk of the two views drifting apart. The focused activity-severity check
covers warning/error/activity classification, newest-first order, the 100-entry
cap, and message-view consistency. macOS Release build and the focused check
pass; Linux and Windows validation remain pending.

## Background layout and preview exception safety (2026-12-06)

The asynchronous Graphviz layout and C++ topology-preview watchers now handle
non-standard exceptions from `QFuture::result()` in addition to standard
exceptions. They report an actionable operation error and still clear the
layout/preview state and schedule watcher cleanup. The synchronous layout
entry point also converts unexpected exceptions into a controller error. The
macOS Release target builds, and layout/zoom stress plus C++ import-path checks
pass (2/2). Linux and Windows validation remain pending; this does not claim to
reproduce or resolve the previously reported visible-session freeze.

## Aggregate CSV plot sampling budget (2026-12-06)

The C++ result CSV reader previously allowed up to 10,000 display points for
every signal in every CSV file. Large result sets therefore multiplied that
limit by both channel and file count, even though their full-resolution files
were already retained separately for export and project portability. The
reader now applies a shared 1.2-million signal-sample display budget across
discovered files and channels, with the existing 10,000-point per-signal cap
for smaller cases. Its min/max bucket decimator continues to preserve
endpoints and narrow extrema, and raw file paths/sample counts are unchanged.
The focused two-file regression (160 signals per file, 10,001 rows each) and
macOS Release build pass. Linux and Windows validation remain pending.

## Canvas GFM adapter defaults (2026-12-06)

The regular PF/DP Canvas adapter and the in-process EMT Canvas adapter now use
shared network-generator rated-power and active-power defaults when those
fields are absent. The generic generator validator and EMT component catalog
use the same constants, and the GFM-specific defaults alias them. This removes
separate `100000`/`30000` defaults from generator construction while preserving
a clear boundary between common generator data and GFM controller parameters.
The macOS Release GUI build, network-validator workflow, and multi-domain
Canvas smoke pass. Linux and Windows validation remain pending. This does not
resolve the separately tracked long-run GFM setpoint-tracking issue.

## Indexed routing escape checks (2026-12-06)

Connection routing now indexes fixed bus, symbol, and label rectangles in
256-unit spatial buckets. Terminal-escape candidates query the nearby buckets
and still use the existing exact segment/rectangle intersection predicate,
avoiding a full obstacle scan for every candidate while preserving routing
semantics. The macOS Release GUI target builds, and the focused layout
persistence and IEEE118 layout/zoom stress tests pass (2/2). An IEEE118
benchmark export completed in 2.98 seconds; its positions and all 525 routes
exactly match the previously captured layout metadata. This is a current
measurement, not a controlled before/after speedup claim. Linux and Windows
validation remain pending.

## Asynchronous simulation preflight (2026-12-06)

Network validation and Canvas/benchmark translation now run on a worker over
copied Qt value data before simulation launch. The preparation flag belongs to
`GuiSimulationRunState`; the controller exposes it to QML, prevents duplicate
starts, supports cancellation, and drops the result if the network, mode,
logging options, or document revision changed while preparation ran. UI state
and errors are still applied on the GUI thread. The completion callback uses
the controller's model revision instead of recursively comparing the full
network `QVariantMap` on the GUI thread.
The macOS Release target builds; the network-validator, EMT Canvas UI,
sequential-run, and EMT simulation-matrix checks pass (4/4), including
cancellation and stale-input cases. Linux and Windows validation remain
pending.

## Plot workspace helper ownership (2026-12-06)

`PlotWorkspaceState` now calls its own signal-catalog and tile/run helpers
directly instead of routing those calls through `Main.qml`. Project workspace
persistence is invoked through its owning state as well. `ResultsDock` now
receives `PlotResultState` and `PlotWorkspaceState` explicitly for plot data,
selection and signal-picker operations; `PlotResultState` no longer calls back
into `Main.qml` for the C++ example classification. This removes the
state-to-root-to-state dependency loops while leaving existing root-window
aliases available to other views. The macOS Release GUI target builds and the
focused `dpsim-gui-plot-workspace` CTest passes (1/1). Linux and Windows
validation remain pending.

## GFM virtual-reactance diagnostic (2026-12-06)

Short P-only DP/EMT runs at 100 μs/50 μs with virtual reactance values of
0.1 Ω, 2 Ω, and 10 Ω still fail the 10 kW tracking check. Raising reactance
changes the response in the expected direction (the final-window P mean rises
from about 4.4 kW to 5.5 kW), but leaves a roughly −3.2 kvar Q excursion and
frequency above nominal. This confirms the plant impedance affects active
power response but that a virtual-reactance default change alone is not a
validated fix; defaults remain unchanged and the shared control/plant mismatch
remains open.

## Canvas selection action boundary (2026-12-06)

`ApplicationActions` and `CanvasContextMenus` now receive
`CanvasSelectionState` explicitly for focus checks, copy/paste, duplication,
rotation, deletion, and selection changes. Those operations no longer bounce
through `Main.qml` wrappers. `NetworkCanvasView`, bus/component delegates, and
the large-network interaction surface now receive the same state owner for
selection changes and stale-selection cleanup. The state object no longer
receives the whole root window: it owns selected/context/copied identity and
receives explicit canvas, viewport, focus, network, and block snapshots. The
root window continues to provide application-level navigation, dialogs, and
canvas presentation through its existing compatibility facade. The macOS
Release GUI target builds; component-drop, large-network interaction, and
imported C++ path CTests pass (3/3), covering paste, rotation focus, and project
layout behavior. Linux and Windows validation remain pending.

## Canvas editing dependency boundary (2026-12-06)

`CanvasEditingState` no longer receives the root window. Canvas, scene, large
network hit area, selection state, viewport state, project workspace state,
palette drag data, and context position are explicit inputs. The canvas view,
delegates, palette, context menu, and auto-layout action now call editing
operations through this state directly instead of routing through
`Main.qml`. macOS Release build plus component-drop, large-network interaction,
and imported-C++ path CTests pass (3/3). Linux and Windows validation remain
pending.

## Canvas geometry dependency boundary (2026-12-06)

`CanvasGeometryState` no longer receives or calls through the root window.
Scene dimensions, network configuration and bus lookup, drag preview, symbol
style and scale, example classification, and theme colors are injected as
explicit inputs. Geometry operations use their owning helpers directly for
bus lookup, symbol classification and sizing, and port-side selection. This
keeps symbol, port, and route geometry in one owner while removing its
dependency on `Main.qml`. The macOS Release GUI target builds; component-drop,
component-port-connection, and large-network-interaction CTests pass (3/3).
Linux and Windows validation remain pending.

## Canvas connection dependency boundary (2026-12-06)

`CanvasConnectionState` now owns the pending-wire value; the root window exposes
it as a compatibility alias for existing menus and delegates. The connection
workflow receives the canvas, geometry and selection owners, canvas glyph
scale, and current component/bus snapshots explicitly. Port picking,
large-network hit testing, selection, and wire start/finish no longer call
back through `Main.qml`. The macOS Release GUI target builds; component-drop,
component-port-connection, and large-network-interaction CTests pass (3/3).
Linux and Windows validation remain pending.

## Network run eligibility boundary (2026-12-06)

`NetworkRunEligibility` now owns only transient busy-state gating. Topology
eligibility lives in the shared `GuiNetworkRunPolicy`, called through the
controller with the current template, configuration, and injected generic C++
classification. The original source-specific and connectivity rules are
preserved. The policy checks generic C++ and built-in cases, Blank Canvas
readiness, connected/disconnected editable networks, and IEEE9 connectivity in
the focused `dpsim-gui-network-validator` verifier. The macOS Release target
builds and that CTest passes (1/1). Linux and Windows validation remain
pending.

## Properties editor dependency boundary (2026-12-06)

`PropertiesEditorState` no longer receives or calls through the root window.
Selected component identity, network configuration, and generic C++ example
classification are explicit inputs from their owning states/controller. Parameter
labels and SI display-unit presentation use the existing shared JavaScript
helpers directly; editability remains controlled by `GuiController`. The
macOS Release target builds, and component-drop, EMT Canvas UI, and C++
import-path checks pass (3/3), covering editable Blank Canvas properties and
the read-only imported C++ property view. Linux and Windows validation remain
pending.

## Parameter table dependency boundary (2026-12-06)

`ParameterTableState` no longer receives or calls through the root window.
Network configuration and generic C++ example classification are explicit
inputs; parameter row labels, signed-value policy, and engineering-unit
presentation come from the shared parameter/unit modules. Selection, editing,
and bulk-edit operations remain in the parameter state/controller boundary.
The macOS Release target builds, and EMT Canvas UI plus C++ import-path checks
pass (2/2), covering native parameter and bulk editing and the imported C++
read-only overview. Linux and Windows validation remain pending.

## Plot workspace dependency boundary (2026-12-06)

`PlotWorkspaceState` no longer receives or calls through the root window. It
receives its project persistence owner and image-capture window explicitly;
plot palette colors are injected. This retains asynchronous image export and
workspace persistence while removing the broad `Main.qml` dependency. The
macOS Release target builds, and focused plot-workspace and project-persistence
checks pass (2/2). Linux and Windows validation remain pending.

## Canvas viewport dependency boundary (2026-12-06)

`CanvasViewportState` no longer receives or calls through the root window.
Canvas scene, diagram, viewport, network canvas, bus snapshot, large-network
classification, and project workspace state are explicit inputs. Fit and
center operations persist through the workspace owner directly. The macOS
Release target builds; layout-persistence, layout/zoom stress, and
project-persistence checks pass (3/3). Linux and Windows validation remain
pending.

## Project workspace dependency boundary (2026-12-06)

`ProjectWorkspaceState` no longer receives or calls through the root window.
It reads and restores plot runs/layouts, parameter-table state, and canvas
viewport state through their owners, using the controller only for the stored
workspace snapshot. The existing restore migration and deferred viewport
restore remain intact. The macOS Release target builds; project-persistence,
plot-workspace, and layout-persistence checks pass (3/3). Linux and Windows
validation remain pending.

## Project document action dependency boundary (2026-12-06)

`ProjectDocumentActionState` no longer receives or calls through the root
window for selection cleanup or workspace persistence. Those operations go to
`CanvasSelectionState` and `ProjectWorkspaceState`; the controller owns model
changes. The dialog view and application window are narrow injected UI
interfaces for save/unsaved-change dialogs and close handling. The macOS
Release target builds; component-drop, project-persistence, and C++
import-path checks pass (3/3). Linux and Windows validation remain pending.

## Application action dependency boundary (2026-12-06)

`ApplicationActions` no longer receives the root window. Save/continue and open
use the document-action/dialog owners; find uses the injected search field;
connection cancellation uses `CanvasConnectionState`; and fit, zoom, and reset
use `CanvasViewportState`. Canvas mode, example class, and the platform shortcut
modifier are explicit values. The macOS Release target builds; component-drop,
project-persistence, and large-network-interaction checks pass (3/3). Linux and
Windows validation remain pending.

## Canvas context menu dependency boundary (2026-12-06)

`CanvasContextMenus` no longer receives the root window. It reads context
selection/position from selection and editing states, uses scheduled-event,
plot-result, and workspace owners for menu actions, and calls the controller for
model changes. It emits one UI signal to Main when an event menu action should
open the events panel. The macOS Release target builds; component-drop, EMT
Canvas UI, and large-network interaction checks pass (3/3). Linux and Windows
validation remain pending.

## Application state composition boundary (2026-12-06)

`ApplicationState` no longer receives the entire `Main.qml` window. Main binds
its controller, canvas/viewport/diagram objects, current model snapshots,
platform-derived appearance values, and narrow UI surfaces explicitly at the
composition point. Child state objects consume those properties or their
owning state objects directly. This removes implicit access through an
application-wide root object and makes the dependency graph inspectable at
construction. The macOS Release target builds; component-drop, EMT Canvas UI,
large-network interaction, project-persistence, and plot-workspace checks pass
(5/5). Linux and Windows validation remain pending.

## Settings and error dialog boundaries (2026-12-06)

`SimulationSettingsPopup` now receives its owning window, controller, theme
colors, and the IEC symbol-style value directly. It reports open/close state
through a visibility signal rather than mutating root-window state.
`SimulationErrorDialog` receives the owning window and only the colors it
needs; it no longer reads through `Main.qml`. The macOS Release target builds,
and the focused EMT canvas UI verifier passes, including settings and error
dialog interactions. Linux and Windows validation remain pending.

## Logging popup dependency boundary (2026-12-06)

`LoggingSettingsPopup` now receives only its owning window, controller, and
theme colors. It no longer reaches through `Main.qml` for geometry or
appearance. The macOS Release GUI target builds; logging-checkbox,
logging-settings, and EMT canvas UI verifiers pass (3/3). Linux and Windows
validation remain pending.

## Bulk parameter dialog boundary (2026-12-06)

`ParameterBulkEditDialog` now gets parameter-row data, engineering-unit
formatting, preview values, validation state, and bulk-apply operations from
`ParameterTableState`. Its remaining UI inputs are the owning window and
explicit theme colors. It no longer calls root-window helper functions. The
macOS Release target builds and the EMT canvas UI verifier passes, including
bulk-edit preview, apply, undo, and redo coverage. Linux and Windows
validation remain pending.

## Application header dependency boundary (2026-12-06)

`ApplicationHeader` no longer receives the root window. Document creation and
built-in demo loading use `ProjectDocumentActionState`; run enablement uses
`NetworkRunEligibility`; configuration edits go to the controller. Display
state, dialog/action maps, shortcut hints, and theme colors are explicit
inputs, and the parameter-table toggle is an output signal. The macOS Release
GUI target builds; component-drop, EMT canvas UI, large-network interactions,
and logging-checkbox/settings checks pass (5/5). Linux and Windows validation
remain pending.

## Canvas toolbar dependency boundary (2026-12-06)

`CanvasToolbar` now uses `CanvasSelectionState` for find,
`CanvasViewportState` for zoom, and `ProjectWorkspaceState` for panel expansion.
Its canvas classification, configuration, selected-template metadata, and theme
values are explicit inputs; it no longer reads or mutates `Main.qml`. The
macOS Release GUI target builds, and component-drop, EMT canvas UI, and
large-network interaction checks pass (3/3). Linux and Windows validation
remain pending.

## Results dock dependency boundary (2026-12-06)

`ResultsDock` now reads expansion state from `ProjectWorkspaceState`, signal
choices from `CanvasSelectionState`, and loading state from
`ProjectDocumentActionState`. Plot/result operations stay with their existing
state owners or the controller. Appearance and network configuration are
explicit inputs, and opening the plot workspace is a signal to the application
composition. The macOS Release target builds; CSV export, plot workspace, and
C++ layout/plots checks pass (3/3). Linux and Windows validation remain
pending.

## Property editor owner boundaries (2026-12-06)

`PropertiesEditor` now reads selection identity from `CanvasSelectionState`,
parameter presentation from `PropertiesEditorState`, validation policy from
`ParameterTableState`, and panel visibility from `ProjectWorkspaceState`.
Ordinary component edits and case-configuration edits go directly to the
controller. The standalone component and case property editors, including
`EditableComponentParameter`, no longer receive or call through the root
window. The EMT-specific property subpanels still use the existing application
context and are the next boundary to extract. The macOS Release target builds;
EMT canvas UI, IEEE9 edits, and component-drop checks pass (3/3). Linux and
Windows validation remain pending.

## EMT source editor dependency boundary (2026-12-06)

`EmtCanvasSourceProperties` now receives network configuration, selection,
`PropertiesEditorState`, muted text color, and the controller directly. EMT
case detection comes from the controller template ID; source parameters are read
through the editor state and edits call the controller. This panel no longer
uses the root-window context. Other EMT property subpanels remain on the
transitional context and are still pending extraction. The macOS Release target
builds; EMT canvas UI and component-drop checks pass (2/2). Linux and Windows
validation remain pending.

## EMT transformer editor dependency boundary (2026-12-06)

`EmtTransformerProperties` now receives the controller, selected component,
`PropertiesEditorState`, current network configuration, and muted color as
explicit dependencies. It no longer calls through the root window for EMT
domain checks, transformer values, or edits. The macOS Release target builds;
EMT canvas UI, component-drop, and Blank Canvas EMT transformer smoke checks
pass (3/3). Linux and Windows validation remain pending.

## EMT branch and load editor dependency boundary (2026-12-06)

`EmtBranchAndLoadProperties` now receives the controller, selected component,
`PropertiesEditorState`, and muted color directly. Field visibility, defaults,
and edits no longer depend on root-window helpers. The macOS Release target
builds; EMT canvas UI, component-drop, and Canvas multi-domain smoke checks
pass (3/3). Linux and Windows validation remain pending.

## EMT converter editor dependency boundary (2026-12-06)

`EmtConverterProperties` now receives the controller, selected component,
`PropertiesEditorState`, and muted color directly. VSI filter/coupling values
are read from the editor state, and edits go to the controller without
root-window access. The macOS Release target builds; EMT canvas UI, Blank
Canvas EMT, and Canvas multi-domain smoke checks pass (3/3). Linux and Windows
validation remain pending.

## EMT passive and generator editor boundaries (2026-12-06)

`EmtPassiveComponentProperties` and `EmtSynchronousGeneratorProperties` now
receive selection and parameter data from their state owners, use the
controller for edits/domain identity, and take muted text color explicitly.
Together with the source, transformer, branch/load, and converter panel changes,
this removes the transitional root-window context from `EmtCanvasProperties`
and `PropertiesEditor`. The entire EMT-specific property subtree now has no
`hostWindow` references. The macOS Release target builds; EMT canvas UI, Blank
Canvas EMT, Blank Canvas transformer, and Canvas multi-domain smoke checks pass
(4/4). Linux and Windows validation remain pending.

## Scheduled events popup dependency boundary (2026-12-06)

`ScheduledEventsPopup` no longer reads root-window state. Event collections and
normalized edit/read-back behavior are owned by `ScheduledEventsState`; model
changes go to the controller. Window geometry, theme colors, and open/close
state signaling are explicit popup inputs/outputs. The macOS Release target
builds; EMT canvas UI and inverter setpoint-event checks pass (2/2). Linux and
Windows validation remain pending.

## Network component delegate dependency boundary (2026-12-06)

`NetworkComponentDelegate` now uses `CanvasGeometryState` for symbol/port
geometry, `CanvasConnectionState` for pending wires and port interaction,
`CanvasSelectionState` for selection, and `CanvasEditingState` for drag
preview/commit coordination. Presentation values are explicit inputs, and
component context-menu placement is owned by `CanvasContextMenus`. The delegate
no longer receives the root window. The macOS Release target builds;
component-drop, EMT canvas UI, and large-network interactions pass (3/3),
including rotation and context-menu workflows. Linux and Windows validation
remain pending.

## Network bus delegate dependency boundary (2026-12-06)

`NetworkBusDelegate` now uses `CanvasGeometryState` for symbol/port layout,
`CanvasConnectionState` for pending-wire and port actions,
`CanvasSelectionState` for bus identity, and `CanvasEditingState` for drag
preview/commit coordination. Bus context-menu placement belongs to
`CanvasContextMenus`, and theme/scale values are explicit inputs. The delegate
no longer receives the root window. The macOS Release target builds;
component-drop, EMT canvas UI, and large-network interactions pass (3/3),
including bus/component rotation and context-menu workflows. Linux and Windows
validation remain pending.

## Large-network interaction dependency boundary (2026-12-06)

`CanvasLargeNetworkInteraction` now uses `CanvasEditingState` for movable-item
hit tests and drag previews, `CanvasSelectionState` for nearest component/bus
selection, `CanvasConnectionState` for terminal hit testing and connection
completion, and `CanvasContextMenus` for context-menu placement. The interaction
surface no longer receives the root window. The macOS Release target builds;
component-drop, layout/zoom stress, and large-network interactions pass (3/3),
including selection, drag, connection, rotation, and context-menu flows. Linux
and Windows validation remain pending.

## Canvas helper dependency boundaries (2026-12-06)

`CanvasGrid` now receives tiling mode and theme as explicit inputs, while
`CanvasSourceOverlays` receives source state, network configuration, and theme
values directly. Both components are detached from the root window. The macOS
Release target builds; C++ import and layout/zoom stress checks pass (2/2).
`CanvasPanHandler` also no longer receives the root window; it emits a pan
signal so the view can cancel auto-fit. Linux and Windows validation remain
pending.

## Component palette dependency boundary (2026-12-06)

`ComponentPalettePanel` now receives palette visibility, example classification,
drag-layer, display, and theme inputs explicitly. It emits requests for hiding
the palette, changing advanced variants, and canceling context placement rather
than mutating `Main.qml`. Drag/drop and palette grouping remain local to the
view. The macOS Release target builds; component-drop, EMT canvas UI, and C++
import-path checks pass (3/3). Linux and Windows validation remain pending.

## Plot workspace view dependency boundary (2026-12-06)

`PlotWorkspaceWindow` and `PlotWorkspaceTile` now use `PlotWorkspaceState` for
layout, synchronization, selection, and tile configuration, with explicit
theme inputs. Generic series data comes from `PlotResultState`; closing the
window updates the owning state. Neither view reads through `Main.qml`. The
macOS Release target builds; plot-workspace and CSV-export checks pass (2/2).
Linux and Windows validation remain pending.

## Parameter table view dependency boundary (2026-12-06)

`ParameterTableWindow` and `ParameterTableRow` now use `ParameterTableState`
for row/column models, sorting, selection, formatting, and read-back, and call
the controller directly for component edits. Theme values and the transient
parent are explicit inputs; neither view accesses `Main.qml`. The macOS Release
target builds; CSV export, component-drop, EMT canvas UI, plot-workspace, and
C++ import checks pass (5/5). Linux and Windows validation remain pending.

## Project dialog dependency boundary (2026-12-06)

`ProjectDialogs` now dispatches file operations through
`ProjectDocumentActionState`, persists through `ProjectWorkspaceState`, and
clears selection through `CanvasSelectionState`. Export progress and integration
state are explicit inputs. `CppExportOptionsDialog` emits integration changes
and receives its parent and theme as inputs; both dialog components are free of
root-window access. The macOS Release target builds; component-drop, project
persistence, and C++ import/export checks pass (3/3). Linux and Windows
validation remain pending.

## Canvas view state-owner boundary (2026-12-06)

`NetworkCanvasView` now receives geometry, connection, selection, editing, and
viewport state owners directly, alongside model snapshots, configuration,
classification, template, scale, and theme inputs. Route geometry/cache
operations, port layout, pending-wire state, selection styling, drag previews,
auto-fit, canvas context menus, and appearance updates no longer call through
`Main.qml`; the view has no `hostWindow` dependency. The macOS Release target
builds; EMT canvas, large-network interaction/rotation, and imported C++ canvas
checks pass (3/3). Linux and Windows validation remain pending.

## Workspace composition boundary (2026-12-06)

`ApplicationWorkspace` now consumes `ApplicationState` and `ApplicationTheme`
directly instead of reading through `Main.qml`. It passes state owners and
presentation values to the header, palette, canvas, properties, and results
views, and emits a plot-workspace request to the root. Advanced palette
visibility now belongs to `ApplicationState`. The macOS Release target builds;
component-drop, EMT canvas UI, and plot-workspace checks pass (3/3). Linux and
Windows validation remain pending.

## Network library view boundary (2026-12-06)

`NetworkLibraryWindow` receives its native transient parent through an
explicit `applicationWindow` property. A source scan finds no
`hostWindow` references outside the composition root (`Main.qml`), completing
the current extraction of standalone QML view dependencies. The macOS Release
target builds; network-library store and EMT canvas UI checks pass (2/2).
Linux and Windows validation remain pending.

## GFM power-step follow-up (2026-12-06)

After rebuilding the current DP/EMT model changes, the focused 0.9-second
P-only diagnostic still fails at 100 μs DP / 50 μs EMT resolution: tail active
power is about 4.4 kW against 10 kW, reactive power drifts to about -3.5 kvar,
and both domains rise to about 50.22 Hz. Their trajectories remain closely
matched. The terminal-power measurement and equilibrium initialization changes
are insufficient to resolve the shared angle/power instability. A finer
25 μs/10 μs run was stopped after confirmed solver progress due its much longer
runtime; this remains an unresolved model issue, with no unsupported gain or
sign adjustment applied. Linux and Windows validation remain pending.

Follow-up diagnostics tested a reversed active-power error polarity and zero
Q-droop gain at the same coarse 0.9-second resolution. Reversing the polarity
worsened the response (tail P about 3.7/3.8 kW, Q about +5.2/+5.0 kvar) and was
reverted. Setting Q-droop gain to zero reproduced the original trajectory
within a small tolerance (tail P about 4.38/4.34 kW, Q about -3.47/-3.60 kvar).
These tests rule out those two simple explanations; the GFM issue remains open.

## Workspace viewport signal ownership (2026-12-06)

Canvas-scale repaint and zoom persistence, along with viewport fit-centering
and pan persistence, now live in `ApplicationWorkspace` beside the views that
emit those signals. The root window no longer handles canvas/viewport-specific
signals. The macOS Release target builds; layout/zoom stress and project
persistence pass (2/2). Linux and Windows validation remain pending.

## Controller lifecycle binding boundary (2026-12-06)

Controller configuration, import/export, layout completion, results,
workspace restoration, and project save/load signals now coordinate through
`ApplicationControllerBindings.qml`. It receives the controller, application
state, selection state, and application window explicitly; `Main.qml` no
longer owns these lifecycle callbacks. The macOS Release target builds; EMT
canvas UI, project persistence, plot-workspace, and loaded-C++ checks pass
(4/4). Linux and Windows validation remain pending.

## Controller lifecycle event interface (2026-12-06)

`ApplicationControllerBindings.qml` no longer requires or calls the root
application window. It emits explicit requests for canvas fitting, workspace
restoration, result updates, plot-run snapshot delivery, and pending document
action continuation. `Main.qml` handles view and presentation work at the
composition boundary, while lifecycle observation stays inside the binding
component. The macOS Release target builds; project persistence, plot workspace,
and loaded-C++ layout/plots checks pass (3/3). Linux and Windows validation
remain pending.

## Network document model state (2026-12-06)

`NetworkDocumentState.qml` now owns template lookup, current-template
classification, diagram bus snapshots, bus lookup, component projections, and
the large-network rendering classification. `ApplicationState` consumes this
model state directly; the composition root retains thin compatibility aliases
for existing controller and verifier access. The macOS Release target builds;
network-library store, built-in benchmark switching, project persistence,
large-network interaction, and loaded-C++ layout/plots checks pass (5/5).
Linux and Windows validation remain pending.

## Project close request boundary (2026-12-06)

`ProjectDocumentActionState` no longer stores an application-window reference.
After the user confirms an unsaved close, it sets the existing one-shot close
allowance and emits `closeRequested`; `Main.qml` owns the native window close
call and its existing `onClosing` guard. The macOS Release target builds, and
project-document, case-roundtrip, project-persistence, and C++ import/export
checks pass (4/4). Linux and Windows validation remain pending.

Save and unsaved-change presentation now use `saveDialogRequested` and
`unsavedChangesDialogRequested` signals from `ProjectDocumentActionState`.
`ApplicationState` and the document-action state no longer hold a dialog-view
reference; `Main.qml` routes each request to the existing dialog. The macOS
Release target builds; project-document, case-roundtrip, and project-persistence
checks pass (3/3). Linux and Windows validation remain pending.

## EMT parameter visibility metadata (2026-12-06)

`ComponentParameterEditor::isDisplayable` now recognizes EMT component kinds
through `Emt3ComponentCatalog` instead of maintaining a smaller second
allowlist. This makes numeric defaults for catalogued generator variants and
other concrete models available to the same parameter presentation path. The
engineering-units verifier checks every numeric default supplied by the
catalog; 320 values are visible. The macOS Release target builds, and
engineering-units, IEEE9 edits, and EMT canvas UI checks pass (3/3). Linux and
Windows validation remain pending.

The same verifier exposed QML warnings from an optional plot-results object
returning undefined into a Boolean binding and absent legacy-load defaults
reaching a numeric editor. The export binding now always evaluates to Boolean,
and those fallback defaults resolve to finite zero values. The verifier
subsequently ran without either warning; the Qt font-alias startup notice
remains.

## Large-network paint bus snapshot reuse (2026-12-06)

The large-network Canvas now builds one bus-ID index from the already prepared
paint snapshot and resolves every connection against that index. A dragged bus
is therefore represented by one shared preview object for all of its connected
edges instead of being looked up and shallow-copied per edge. No numerical or
layout behavior changes. The macOS Release target builds; layout/zoom stress
and large-network interaction checks pass (2/2). This verifies the paths but
does not quantify a frame-time improvement; Linux and Windows validation remain
pending.

## Plot image export presentation boundary (2026-12-06)

`PlotWorkspaceState` no longer stores a reference to its window. For raster
and vector snapshot exports it creates the temporary target path and emits
`workspaceImageExportRequested`; `PlotWorkspaceWindow` performs
`grabToImage`, then asks the controller to finish or clean up the export.
CSV export remains on the data-state path. The macOS Release target builds;
plot-workspace and CSV-export checks pass (2/2). Linux and Windows validation
remain pending.

## DP voltage summary under phase logging (2026-12-06)

When DP phase logging is disabled while bus-voltage RMS logging remains
enabled, `DpsimNetworkResultReader` now derives one three-phase voltage RMS
per-unit series for each bus from its three complex phasors. This preserves a
useful plot selection for the saved logging configuration instead of silently
dropping all bus-voltage traces. The CIM run verifier now temporarily enables
the phase signals it needs and restores the user's logging settings. The
macOS Release target builds; focused IEEE 9-bus DP and EMT PF-initialization
checks pass. Linux and Windows validation remain pending.

## Project close and library-open ownership (2026-12-06)

`ProjectDocumentActionState` now owns the close decision, including operation
guards, workspace persistence, the unsaved-changes prompt, and the explicit
discard-close continuation. Opening a saved network from the Network Library
uses the same project-open transition as the File dialog. `Main.qml` now only
translates the close event and library selection into those state-owner calls.
The macOS Release target builds and project-persistence verification passes;
interactive close-dialog validation and Linux/Windows validation remain
pending.

## Platform-standard delete shortcuts (2026-12-06)

Component and bus deletion now use Qt's `StandardKey.Delete`, so the native
key sequence is selected for each supported desktop platform. The component
interaction verifier compares the resolved action hint with Qt's platform
binding; the existing platform CI matrix runs the verifier on macOS, Linux,
and Windows. Component-context event capability checks also tolerate the
scheduled-event state owner not being initialized yet, avoiding startup QML
TypeErrors while keeping unavailable actions disabled. The local macOS Release
build and focused component-drop workflow pass with no context-menu TypeErrors.
Linux and Windows execution remain pending.

## Context-menu and editor state ownership (2026-12-06)

The application root now delegates context-menu event support, event creation,
and result selection to `CanvasContextMenus`, which selects result signals
through the shared `PlotResultState` policy. Its scheduled-event state input is
explicitly bound at the application root, and unused root-level power-flow-role
and event-type policy duplicates are removed. Nested scheduled-event and
parameter table handlers now read their captured state owners instead of
relying on QML delegate scope. The macOS Release build, component-drop, and EMT
canvas UI checks pass; verbose EMT output no longer contains event-popup or
parameter-row TypeErrors. Linux and Windows validation remain pending.

## Canvas paint bus snapshot reuse (2026-12-06)

The regular network renderer now resolves connection route-bend context from
the indexed drag-preview bus snapshot already used for endpoint positions.
This avoids repeated configuration lookups and prevents a moved bus from being
represented by stale data during painting. It is a targeted lookup/snapshot
cleanup; no frame-time gain is claimed. The macOS Release build,
component-drop, and layout/zoom stress checks pass. Linux and Windows validation
remain pending.

## Parameter-table state ownership (2026-12-06)

`ParameterTableState` now owns the parameter table API used by the interface and
focused C++ verifiers. `Main.qml` no longer republishes its formatting, row,
column, selection, bulk-edit, and refresh methods as root-window wrappers. The
macOS Release target builds, and targeted IEEE118-open, C++ import/export, and
IEEE9 CIM-canvas checks pass. The large-network verifier confirms all parameter
tabs populate but still fails its separate IEEE118 middle-button pan check.
Linux and Windows validation remain pending.

## Canvas-selection state ownership (2026-12-06)

Search, selection, rotation, clipboard, deletion, and text-focus operations now
run through `CanvasSelectionState` instead of root-window forwarding methods.
The global zoom shortcut filter receives the selection state explicitly. The
macOS Release target builds, and component-drop, benchmark-switching, C++ import
path, and IEEE9 CIM-canvas checks pass.

## Large-network overview visibility (2026-12-06)

Large-network IEC bus and component delegates remain active at the supported
2% minimum zoom, and their glyph scaling keeps symbols visible when the full
network is fitted. The pan verifier now zooms before dragging, because a fully
fitted canvas has no scroll extent, and asserts visible IEEE118 symbols. The
macOS Release target builds; large-network interaction, benchmark-switching,
and IEEE118-open checks pass. Linux and Windows validation remain pending.

## Property-editor state ownership (2026-12-06)

Removed root-window forwarding for selected component data, parameter rows,
setpoint support, title, and value lookup. QML and C++ verification callers now
query `PropertiesEditorState`; selection mutations still go through
`CanvasSelectionState` so its bindings remain intact. The macOS Release target
builds, and engineering-units plus IEEE39 CIM-canvas checks pass.
