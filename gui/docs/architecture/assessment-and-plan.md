# DPsim GUI architecture audit and staged plan

## Scope and baseline

Initial audit and synchronization were performed from branch `codex/gui-mvp`, commit `e34f0acbe30c88eb5c7c4e0e4d1509ad6e473cf5`. The local tree was clean before synchronization; the nine upstream commits were fast-forwarded. The current source inventory reflects the extracted component verifiers and shared quarter-turn geometry rules.

Current source sizes and responsibilities:

| File | Lines | Observed responsibility |
|---|---:|---|
| `gui/main.cpp` | 17,333 | Application/bootstrap, command-line paths, and the remaining compiled-in verification suite |
| `gui/LayoutZoomStressVerifier.cpp` | 606 | Test-only IEEE9/39/118 interaction stress, Linux CPU/RSS telemetry, and an IEEE39 edit/simulation/plot/persistence workflow |
| `gui/ComponentDropVerifier.cpp` | 336 | Test-only palette search/drop, context placement/paste, and canvas drag-preview verification |
| `gui/ComponentPortConnectionVerifier.cpp` | 408 | Test-only rotated drag/preview/undo and blank-canvas/IEEE39 port/tap connection verification |
| `gui/UndoRedoVerifier.cpp` | 222 | Test-only document edit, component operation, event, and undo/redo verification |
| `gui/GuiController.cpp` | 8,302 | QML API, editable configuration, edits/undo, persistence, import/export, logging, results, and run lifecycle |
| `gui/Main.qml` | 6,301 | Main window, editing and canvas, component geometry/hit testing, settings/events/dialogs, plot workspace; derived bus lookup and debounced viewport persistence |
| `gui/DpsimEmt3CaseGenerator.cpp` | 3,938 | Canvas translations and extensive C++ generation for EMT component cases |
| `gui/DpsimNetworkRunner.cpp` | 3,813 | Network parsing, PF initialization, DP/EMT model assembly, event handling, CSV parsing and result mapping |
| `gui/DpsimTopologyLayout.cpp` | 2,762 | Topology layout and rendered-topology parsing |
| `gui/ComponentGeometry.h` | 78 | Shared quarter-turn normalization, port-side rotation, component and busbar anchor distances, and axis rules |
| `gui/SimulationAdapter.cpp` | 1,074 | Template discovery and in-process/process/generated-case dispatch |
| `gui/ResultPlot.qml` | 503 | Plot rendering, sampling cache, zoom/pan, hover and overlays |
| `gui/ComponentModelRegistry.cpp` | 188 | Domain-specific component model mappings |
| `gui/GuiZipArchive.cpp` | 339 | Project and plot archive reading/writing |
| `gui/GuiOutputRetention.cpp` | 78 | Result output retention policy |

The focused diagram is in [AS-IS](as-is.md); the proposed structure is in [TO-BE](to-be.md).

## Architecture findings

### Coupling and responsibility concentration

- `GuiController` combines QML-facing commands with document state, edit/undo history, recovery, project serialization, CIM/C++ import/export, plot archive operations, result export, settings, layout coordination, and simulation orchestration. Changes to these paths can affect several unrelated workflows.
- `Main.qml` combines presentation with a substantial amount of network interpretation: canvas hit testing, connection previews, rotation/orientation/anchor logic, component editing, event/settings panels, project dialogs, and plot workspace serialization. Source-specific bus and component projection now live in `CanvasModel.js`; component search, selection, and large-network hit testing live in `CanvasSelectionState.qml`, which also drops selections whose model objects were removed. Run-button readiness lives in `NetworkRunEligibility.qml`. The host keeps compatibility entry points, while simulation preflight remains authoritative in C++.
- `main.cpp` is exceptionally large because product startup and many `--verify-*` cases share one translation unit/executable. This length is not all runtime UI logic, but it raises compile, review, and test ownership costs.
- `DpsimNetworkRunner.cpp` joins input parsing, reference PF initialization, distinct DP and EMT assembly, events, CSV reading/decimation, and result construction. Domain model assembly must remain distinct; common data handling is a safer extraction seam.
- `DpsimEmt3CaseGenerator.cpp` carries the large source-generation path alongside canvas-to-network and in-process EMT translations. It is a high-regression area due to model coverage and C++ import/export compatibility.
- `DpsimTopologyLayout` is separate from the QML canvas, but `Main.qml` also owns rendering geometry and interaction geometry. A renderer type called `SystemTopologyRenderer` is not present under `gui/` at this commit; the visible renderer is QML plus `SvgSymbolImageProvider`.

### State ownership and communication

- The controller's `m_configuration` is the canonical mutable network/simulation `QVariantMap`; QML reads it through `configuration` and edits it through controller invokables.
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
| 3 | Continue extracting verification cases out of `main.cpp` while retaining CLI names | Smaller entrypoint and test ownership | Test harness behavior and CMake registration | `LayoutZoomStressVerifier`, `ComponentDropVerifier`, `ComponentPortConnectionVerifier`, and `UndoRedoVerifier` are separate test-only modules; the interaction verifiers pass focused coverage, with port connection repeated 10 times offscreen and under XCB; continue one cohesive group at a time |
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
| Select, inspect, and edit supported properties | Covered by `power-flow-roles`, `benchmark-switching`, and `network-benchmarks` | Canvas parameter overview and imported equipment details are covered by `cim-canvas` and `cim-parameter-overview-ieee118`; IEEE39/118 transformer-ratio edits now pass through the QML editor into the shared simulation case spec; other CIM edit paths remain partial | Imported topology and parameters are intentionally read-only because the authored executable cannot accept arbitrary GUI edits; the property panel exposes values as non-editable and says the run uses the authored model | Covered for component placement, parameter/settings editing, and event paths by `emt3-canvas-ui`, `canvas-settings`, and `large-network-interactions` |
| Simulation configuration and PF/DP/EMT behavior | Covered for supported template/domain combinations by `network-benchmarks` and `sequential-runs`; unsupported combinations remain explicitly rejected | Bundled imported cases have PF/DP/EMT checks in `cim-import-ieee9/39/118` and `cim-dp-pf-initialization-ieee9/39/118`, `cim-emt-pf-initialization-ieee9/39/118`; profile/domain limitations are reported by import validation | Authored execution is supported; the GUI does not claim to reconstruct or switch the domain of arbitrary C++ source. Per-example domain coverage remains partial | Covered for supported registry-backed components and events by `network-benchmarks`, `emt3-canvas-ui`, `sequential-runs`, and the SSN regressions |
| Save/reopen, results, and plotting | Project, layout, and plot persistence are covered by `project-persistence`, `layout-persistence`, and `plot-workspace`; built-in-specific plot-run switching coverage remains partial | CIM canvas verifier saves and reloads a rotated imported project; result reload/plot coverage across every profile remains partial | `cpp-import-path` saves and reloads the rotated imported topology; source-specific result reload and plot coverage remains pending | Covered by integrated save/reopen, repeated-run, and plot checks in `layout-zoom-stress`, `project-persistence`, and `plot-workspace` |
| Auto-layout, zoom, and canvas interaction | Covered for built-in switching and large networks by `layout-zoom-stress` and `large-network-interactions` | Canvas import checks cover completed auto-layout and fit-to-view; source-specific zoom/pan interaction coverage remains partial | `cpp-import-path` moves an imported block, triggers the shared Auto Layout action, verifies resulting routes/canvas dimensions, and checks zoom responsiveness | Covered by `layout-zoom-stress`, `component-port-connection`, and `large-network-interactions` |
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

## Built-in demo workflow extraction (2026-12-04)

Synchronous and asynchronous built-in CIM demo loading now live in
`GuiControllerExamples.cpp`, including applying the shipped layout cache while
preserving the existing signal batching and saved-project behavior. The
controller constructor and shared logging/query facade remain in
`GuiController.cpp`. The macOS Release GUI build passed. Linux and Windows
validation remain pending.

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

C++ source import/export, CIM profile import/export, and integrated-source
registration now live in `GuiControllerInterchange.cpp`. The built-in demo
entry points live in `GuiControllerExamples.cpp` and use the shared CIM import path.
The QML-facing controller still owns operation state and applies completed
results on its thread; the existing C++/CIM services continue to own parsing,
mapping, and serialization. The auto-layout input signature is now a small
shared `GuiLayoutConfiguration` utility used by both layout and demo loading.
The macOS Release GUI built, and the C++ read-only import, import/export, and
source-path checks passed (3/3). No `examples/cim/` examples were run. Linux
and Windows validation remain pending.

## Controller simulation lifecycle extraction (2026-12-04)

Preflight, validation highlighting, run IDs and revisions, worker launch,
progress updates, cancellation, result publication, and contextual failure
reporting now live in `GuiControllerSimulation.cpp`. The same controller API
and worker/thread ownership remain in place. Model identifiers used in
diagnostics now come from the shared `GuiModelIdentifiers` helper. The macOS
Release GUI built, and the sequential-runs workflow passed. Linux and Windows
validation remain pending.

## Controller auto-layout extraction (2026-12-04)

Synchronous and asynchronous auto-layout orchestration, stale-request
coalescing, imported-C++ layout application, and rendered orientation helpers
now live in `GuiControllerLayout.cpp`. Graphviz computation still runs through
`DpsimTopologyLayout`, and async results are applied on the controller thread.
Shared layout configuration cleanup stays in `GuiLayoutConfiguration`. The
macOS Release GUI built, and the layout/zoom stress plus large-network
interaction checks passed (2/2). Linux and Windows validation remain pending.

## Controller canvas-editing extraction (2026-12-04)

Component properties, events, bus/line/load/transformer edits, component
placement/connections/movement/deletion/rotation, and C++ topology preview
orchestration now live in `GuiControllerCanvas.cpp`. ID allocation is local to
the edit module, while parameter and event policy continue to use their
existing shared services. The macOS Release GUI built, and the canvas-settings,
component-drop, port-connection, and undo/redo checks passed (4/4). Linux and
Windows validation remain pending.

## Controller document state extraction (2026-12-04)

Project fingerprints, modified/saved state, template and mode transitions,
blank/starter model setup, and snapshot-based undo/redo now live in
`GuiControllerDocument.cpp`. The startup controller retains construction and
service wiring; undo merge behavior and emitted state signals are unchanged.
The macOS Release GUI built, and the benchmark-switching, project-persistence,
and undo/redo checks passed (3/3). Linux and Windows validation remain pending.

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

`ScheduledEventsState.qml` now owns event-support availability, target discovery,
allowed-parameter projection, labels, engineering units, and display conversion.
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

Generated EMT and standalone C++ example builds/runs, process cancellation,
bounded output capture, progress extraction, preview workspace setup, and
topology-file handling now live in `DpsimExternalSimulationRunner`. The
`SimulationAdapter` retains network-source/domain dispatch and delegates these
external execution paths. The GUI already invokes simulation and C++ preview
through `QtConcurrent`; synchronous waiting is retained only inside the worker
service and direct command-line verifier calls. The macOS Release GUI builds,
and the existing EMT canvas, C++ import/export, C++ import path, network
validation, and sequential-run workflows pass (5/5). Linux and Windows
validation remain pending.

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
