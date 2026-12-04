# DPsim GUI architecture — TO-BE proposal

This is a low-risk target for incremental extraction, not a claim about the current code. Keep one shared Qt 6/QML/C++ implementation and CMake build across macOS, Linux, and Windows; retain the adapter boundary, preserve all file formats and solver paths, and avoid moving DPsim Core algorithms. Isolate native packaging and unavoidable platform behavior behind small adapters. Do not start a structural change until its current behavior has a regression check.

```mermaid
flowchart TB
  subgraph FE[Frontend — Qt Quick]
    Main[Main.qml\nviews, canvas gestures, dialogs and presentation]
    Plot[ResultPlot.qml + EngineeringUnits.js\nplot presentation and interaction]
    ViewState[Ephemeral UI state\nselection, open panels, drag preview, viewport]
    Main <--> ViewState
    Main --> Plot
  end

  subgraph APP[Application layer — one facade, explicit ownership]
    Bootstrap[main.cpp\nstartup, platform integration and process entry]
    Facade[GuiController\nsmall QML-facing command/query facade]
    Document[Network document state\nconfiguration, edit revision and undo history]
    UiPrefs[UI preferences\nlogging, theme, canvas appearance]
    RunState[Run lifecycle\nactive run id, cancellation, progress, status and error]
    Workspace[Plot workspace state]
    Bootstrap -->|owns| Facade
    Facade --> Document
    Facade --> UiPrefs
    Facade --> RunState
    Facade --> Workspace
    Facade <--> Main
  end

  subgraph BACK[Backend services — cohesive modules, no extra framework]
    Registry[Component model registry and palette catalog]
    Validation[Network validation]
    Layout[Topology layout service]
    Persistence[Project and recovery persistence\n.sim compatibility, atomic writes, plot snapshots]
    Library[NetworkLibraryStore\nsaved network index and validation history]
    Interchange[Import/export services\nC++ source resolution/export and asynchronous CIM/CGMES import/export]
    Adapter[SimulationAdapter\nQt-value boundary and dispatch]
    Results[DpsimNetworkResultReader and result services\nCSV extraction, signal metadata, display sampling]
    Renderer[Canvas rendering in QML\nshared orientation and anchor calculations]
    Document --> Registry
    Document --> Validation
    Document --> Layout
    Facade --> Persistence
    Facade --> Library
    Facade --> Interchange
    Facade --> Adapter
    Adapter --> Results
    Main --> Renderer
    Renderer --> Document
  end

  subgraph SIM[Simulation services — distinct domain paths]
    CanvasMap[Canvas network translation\nshared model mapping, unit conversion and signal names]
    CaseSpec[DpsimNetworkCaseSpec\nconfiguration parsing, SI conversion and validation]
    RunPolicy[DpsimNetworkRunPolicy\nmode, model-domain and event support validation]
    Runner[DpsimNetworkRunner\nshared run orchestration and domain assembly]
    PF[DpsimNetworkPowerFlow\nPF assembly, execution and result mapping]
    DP[DpsimNetworkDpRunner\nthree-phase DP SSN assembly, events and execution]
    EMT[EMT assembly and execution]
    CppPath[Standalone / generated C++ execution]
    Core[DPsim Core numerical models and solvers\nunchanged algorithms]
    Adapter --> CanvasMap
    CanvasMap --> CaseSpec
    CaseSpec --> RunPolicy
    RunPolicy --> Runner
    CanvasMap --> CppPath
    Runner --> PF
    Runner --> DP
    Runner --> EMT
    PF -->|initialization state| DP
    PF -->|initialization state| EMT
    PF --> Core
    DP --> Core
    EMT --> Core
    CppPath --> Core
    Runner --> Results
    CppPath --> Results
    Results -->|one completed result payload| RunState
  end

  subgraph IO[Persistence and platform interfaces]
    Files[User project files, examples, result files]
    Preferences[QSettings]
    Linux[Linux packaging\nsystem Qt, executable, desktop file and icon]
    Mac[macOS app bundle\nQt/QML deployment and bundle metadata]
    Windows[Windows packaging\nQt deployment and native executable metadata]
    Persistence <--> Files
    Library --> Preferences
    Interchange <--> Files
    UiPrefs <--> Preferences
    Bootstrap --> Linux
    Bootstrap --> Mac
    Bootstrap --> Windows
  end

  RunState -->|signals and properties| Main
  Workspace --> Plot
  Results -->|stable result maps and series metadata| Plot
  Validation -->|issues keyed by component id| Main
```

## Intended ownership rules

1. Keep the network document as the single authoritative editable state. QML owns only presentation and transient gestures; it submits commands and does not maintain a second network model.
1. Keep `GuiController` as the QML-facing facade while extracting only cohesive implementations with stable tests. Avoid exposing DPsim Core types to QML.
1. Keep PF, DP, and EMT assembly separate wherever model semantics differ. Share only proven configuration parsing, validation, unit conversion, identifiers, and result metadata.
1. Keep the single-phase power-flow builder and result projection in `DpsimNetworkPowerFlow`; dynamic runners may consume its solved model as initialization without owning or duplicating PF assembly.
1. Keep `.sim`, C++ and CIM/CGMES interchange behavior versioned and covered by roundtrip tests before moving serializers or parsers.
1. Let each run own its cancellation, temporary output, result identity, and cleanup. Publish one completed result payload; retain progress updates at a measured cadence.
1. Keep macOS, Linux, and Windows UI, simulation, import/export, and model mapping shared. Platform-specific code stays behind packaging/bootstrap adapters.
1. Keep mode, dynamic model-domain, and scheduled-event applicability checks in `DpsimNetworkRunPolicy`; keep solver model creation and numerical execution in `DpsimNetworkDpRunner` and `DpsimNetworkEmtRunner`.

## Changes from AS-IS

- Make the current implicit state boundaries explicit: editable document, UI preferences, workspace, and run lifecycle.
- Keep `GuiController` as the stable QML facade while placing cohesive preference and presentation adapters in focused translation units; `GuiControllerUiSettings.cpp` now owns theme, logging preferences, canvas appearance, and QML-facing geometry wrappers.
- Keep results and workspace operations grouped behind the same facade; `GuiControllerResults.cpp` now owns plot-run snapshots, CSV/image exports, and saved plot layouts while preserving controller-thread completion notifications.
- Keep project save/load and recovery orchestration together in `GuiControllerProject.cpp`; `GuiProjectStore` remains the format and filesystem service, and live controller state still changes on the GUI thread.
- Keep C++ and CIM interchange orchestration in `GuiControllerInterchange.cpp`; the existing format-specific services remain responsible for parsing, mapping, and serialization.
- Keep run preflight and lifecycle notifications in `GuiControllerSimulation.cpp`; simulation calculation remains in `SimulationAdapter` and the domain-specific runners.
- Keep standalone C++ and generated EMT process builds/runs in `DpsimExternalSimulationRunner`; GUI entry points dispatch these blocking Qt process loops through `QtConcurrent`, while command-line verification may call them synchronously.
- Parse editable network configuration, normalize units, and validate a solver-ready case snapshot in `DpsimNetworkCaseSpec`; keep PF, DP, and EMT model assembly and execution in the runner paths.
- Keep auto-layout request coalescing and GUI-thread result application in `GuiControllerLayout.cpp`; snapshot layout calculation remains in `DpsimTopologyLayout`.
- Keep canvas mutation commands and topology preview orchestration in `GuiControllerCanvas.cpp`; parameter and scheduled-event rules remain in their shared services.
- Keep project fingerprinting, editable document state, model selection, and snapshot undo/redo in `GuiControllerDocument.cpp`; the `GuiController` constructor remains the composition point.
- Keep built-in CIM demo selection and its layout-cache application in `GuiControllerExamples.cpp`; `GuiController.cpp` remains focused on controller construction and shared facade behavior.
- Keep scalar and component parameter edits in `GuiControllerParameters.cpp`, and scheduled canvas event edits in `GuiControllerEvents.cpp`; both retain the same QML facade and shared parameter/event policy services.
- Keep EMT canvas component creation, connection, movement, deletion, duplication, rotation, and power-flow role changes in `GuiControllerComponents.cpp`; generic bus/branch canvas edits and topology preview stay in `GuiControllerCanvas.cpp`.
- Keep compact results, signal selection, plots, and activity-log presentation in `ResultsDock.qml`; `Main.qml` provides the host window state and controller facade.
- Keep the application header and menu presentation in `ApplicationHeader.qml`; shared commands and native shortcut resolution live in `ApplicationActions.qml`, while `Main.qml` exposes compatibility aliases and passes grouped maps to the header and canvas.
- Keep canvas rendering, scene layers, port hit targets, and canvas-local controls in `NetworkCanvasView.qml`; host window logic remains the shared command/state owner and the canvas component exposes stable visual aliases for zoom, selection, and view persistence.
- Cache derived route coordinates and bounds in `CanvasGeometryState.qml` by the current network configuration, and invalidate them when that snapshot changes; keep the cached data flat so repainting does not allocate an object for every route point.
- Keep model-to-artwork mapping, busbar glyph sizing/orientation, port placement, SVG asset selection/tint, component symbol sizing, port-side selection, port offsets, and rotated-connection geometry in `CanvasGeometryState.qml`; rendering, hit testing, and connection editing use the host's compatibility functions to share those rules.
- Keep canvas selection projection and copy/duplicate/rotate/delete/paste eligibility and commands in `CanvasSelectionState.qml`; include context-menu component deletion, while the host retains selection properties and stable functions for actions, menus, and the canvas view.
- Keep terminal and bus-port picking, pending-wire transitions/completion, post-edit connection checks, and overview-canvas connection hit testing in `CanvasConnectionState.qml`; both canvas views retain the same host entry points and controller connection command.
- Keep auto-layout requests, palette drop/context placement commands, drag preview projection, and large-network movable hit selection in `CanvasEditingState.qml`; `Main.qml` retains stable host functions and aliases while the state module owns the editing workflow shared by the toolbar, palette, context menus, and canvas gestures.
- Keep the component palette panel, SSN variant filtering, folder collapse state, and palette drag state/gesture in `ComponentPalettePanel.qml`; `Main.qml` retains aliases for the drag overlay and selection and placement command entry points used by the rest of the application.
- Keep canvas, bus, and component context menu presentation in `CanvasContextMenus.qml`; `Main.qml` supplies the existing host state and action objects, then positions the menu for the selected canvas target.
- Keep canvas zoom, fit-to-view, viewport centering, and auto-fit cancellation in `CanvasViewportState.qml`; preserve host entry points and share the same state with project workspace restore and layout completion.
- Keep selected component properties and case-level parameter controls in `PropertiesEditor.qml`; build selected component data and display rows in `PropertiesEditorState.qml`, while the host window owns selection, validation, and edit commands.
- Keep network-source-specific Run-button readiness in `NetworkRunEligibility.qml`; the host window exposes the stable `canRunCase()` entry point, while simulation validation and preflight remain authoritative in the controller and `GuiSimulationPreflight`.
- Keep scheduled-event target and parameter projection, support availability, and display-unit formatting in `ScheduledEventsState.qml`; preserve host compatibility functions while the controller and shared event services continue to own edits and execution policy.
- Keep parameter overview row building, filtering, sorting, selection, sizing, and validated bulk edits in `ParameterTableState.qml`; the root window exposes compatibility aliases for persisted view state and existing UI commands.
- Keep archived plot runs, signal choices, tile overlays/time ranges, saved plot layouts, CSV column projection/export, image export orchestration, and synchronized chart state in `PlotWorkspaceState.qml`; keep project-wide workspace snapshot serialization, migration, and restore in `ProjectWorkspaceState.qml`, with `Main.qml` coordinating lifecycle and plot-window visibility.
- Keep mode/metric result selection, plot units/ranges, and logged-signal projections in `PlotResultState.qml`; the host window exposes compatibility functions for the results dock and existing workflows.
- Keep project file pickers, unsaved-change/recovery prompts, and save/load progress presentation in `ProjectDialogs.qml`; `Main.qml` retains document-action policy and owns pending document state.
- Keep system/light/dark resolution and the shared semantic color palette in `ApplicationTheme.qml`; `Main.qml` exposes aliases so every panel and auxiliary window consumes the same theme values.
- Keep save-before-switch decisions, pending document-action dispatch, and load/import kickoff in `ProjectDocumentActionState.qml`; `Main.qml` retains stable host functions and pending-action properties, while `ProjectDialogs.qml` remains presentation-only.
- Keep the application header and menu presentation in `ApplicationHeader.qml`; action objects and platform-native shortcut resolution remain owned by `Main.qml` and are passed into the shared header.
- Keep C++ source resolution/export, CIM/CGMES archive parsing/mapping, and project persistence in cohesive modules; C++ services, CIM ZIP expansion, worker-side import preparation, and worker-side export are now in place, while the controller retains UI state changes.
- Keep the canvas in Qt Quick, but centralize geometry/rotation/anchor rules shared between previews, rendering, hit testing, and connections.
- Separate application startup from the large built-in verification suite so production startup remains small and each regression suite has a clear home; retain the existing command-line verification behavior while migrating.
- Move the real CIM canvas and parameter-overview workflow out of `main.cpp` into `CimCanvasVerifier.cpp`; keep the same CLI flag and result contract while continuing to migrate remaining verifier dispatch paths.
- Preserve the current simulation adapter and distinct PF/DP/EMT paths. The diagram does not prescribe solver or numerical changes.
