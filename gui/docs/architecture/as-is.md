# DPsim GUI architecture — AS-IS

Architecture map refreshed after the topology stages and QML verifier command group were extracted. Configuration-to-topology mapping lives in `DpsimTopologyInputBuilder`; `DpsimTopologyGridLayout` now orchestrates focused Graphviz seeding, backbone refinement, bus placement, component placement, connection routing, and result finalization modules behind the `DpsimTopologyLayout` facade. The controller coalesces overlapping topology-layout requests, and `GuiLayoutResultApplier` applies rendered geometry and connection ports to built-in and imported-C++ project state. Post-startup GUI verifier commands dispatch through `GuiQmlVerificationDispatcher`; process startup remains in `main.cpp`. `GuiPaths` owns Graphviz plugin candidate and config-version resolution for macOS bundles, Linux installs, Windows packages, and build trees. `ComponentGeometry` supplies rotation, port-side, component-anchor, and busbar-anchor rules to QML and topology layout. `CanvasEventEditor` supplies one eligible event-target list to both the QML editor and C++ event creation. `GfmParameterScaling` owns physical scaling and controller tuning shared by DP and EMT network builders. Simulation preflight and C++ source import/export are cohesive services, while the controller remains the application facade and owns UI-facing state transitions.
Undo command history and snapshot-restore guards are owned by
`GuiEditHistoryState`; theme, canvas appearance, symbol style, and logging
preferences are owned by `GuiUiPreferencesState`. The controller exposes its
existing QML property and undo/redo APIs. This diagram describes the checked-in
implementation, not a proposed design.

```mermaid
flowchart TB
  subgraph FE[Frontend — Qt Quick]
    MainQML[Main.qml\nApplicationWindow, canvas, component editing, events, settings, dialogs, workspace]
    PlotQML[ResultPlot.qml\nCanvas-based traces, axes, zoom and hover]
    Units[EngineeringUnits.js]
    Symbols[SymbolImage.qml + SVG assets]
    QMLState[Ephemeral QML state\nselection, drag and wire previews, panels, plot tile layout]
    ScheduledEvents[ScheduledEventsState.qml\nparameter labels and engineering-unit presentation]
    MainQML --> PlotQML
    MainQML --> Units
    MainQML --> Symbols
    MainQML <--> QMLState
  end

  subgraph APP[Application/controller layer — gui/]
    Entry[main.cpp\nQGuiApplication, startup, QML registration, pre-QML commands and event loop]
    QmlVerifier[GuiQmlVerificationDispatcher\npost-startup GUI and QML verifier dispatch]
    Ph3SsnSmoke[DpsimPh3SsnSmokeCommand\nDP/EMT three-phase SSN simulation smoke workflow]
    PvGeneratorSmoke[CanvasPvGeneratorSmokeCommand\nPV generator PF/DP/EMT smoke workflow]
    MultiDomainSmoke[CanvasMultiDomainSmokeCommand\nSSN-only canvas PF/DP/EMT workflow]
    SimulationCommands[GuiSimulationCommandDispatcher\nsimulation, model-policy and project verification commands]
    CimSimulation[CimSimulationVerifier\nintegrated imported CIM PF/DP/EMT verification workflow]
    CimLayoutCache[GuiCimLayoutCacheCommand\nbuilt-in CIM layout-cache export and verification]
    SymbolAssets[GuiSymbolAssetsVerifier\nlegacy and oriented SVG/tint plus live QML asset checks]
    InProcessEmtVerifier[InProcessEmtCanvasVerifier\ntest-only native EMT canvas modes, logging, events and cancellation]
    RunCaseCommand[GuiRunCaseCommand\nportable --run-case parsing, cancellation and result output]
    CppExampleCommands[GuiCppExampleCommandDispatcher\nlist, preview and layout/plot verification]
    StressVerifier[LayoutZoomStressVerifier\ntest-only IEEE9/39/118 interaction stress and workflow]
    DropVerifier[ComponentDropVerifier\ntest-only palette search/drop, placement and drag-preview workflow]
    PortVerifier[ComponentPortConnectionVerifier\ntest-only blank-canvas and IEEE39 terminal/tap connection workflow]
    UndoVerifier[UndoRedoVerifier\ntest-only document, component, event and undo/redo workflow]
    LoggingVerifier[LoggingSettingsVerifier\ntest-only logging preference persistence]
    Controller[GuiController\nQ_PROPERTY / Q_INVOKABLE API, edit commands, lifecycle and coordination]
    EventEditor[CanvasEventEditor\nshared event target selection and event validation]
    Config[GuiController::m_model.configuration\ncanonical network and simulation configuration QVariantMap]
    Workspace[GuiController::m_workspaceState\nplot workspace snapshot]
    OtherState[Controller state\nmode, template, logging, results, errors, progress, recovery, modified fingerprint]
    Registry[ComponentModelRegistry\ncomponent kind → PF / DP / EMT model names]
    Catalog[Emt3ComponentCatalog\ncanvas palette metadata and electrical defaults]
    Validator[NetworkValidator\npreflight and domain validation]
    Layout[DpsimTopologyLayout\nlayout facade, imported topology/SVG parsing]
    LayoutResult[GuiLayoutResultApplier\nshared rendered geometry and port-state updates]
    InputBuilder[DpsimTopologyInputBuilder\nconfiguration to typed topology snapshot]
    GridLayout[DpsimTopologyGridLayout\nGraphviz-seeded layout pipeline orchestration]
    GraphvizLayout[DpsimTopologyGraphvizLayout\noptional neato invocation and coordinate extraction]
    Backbone[DpsimTopologyBackboneLayout\ncore extraction, cycle refinement and radial placement]
    BusLayout[DpsimTopologyBusLayout\nbus orientation and collision resolution]
    SymbolGeometry[DpsimTopologySymbolGeometry\ncomponent symbol, label, terminal and collision geometry]
    ComponentPlacement[DpsimTopologyComponentPlacement\ncomponent collision and terminal-corridor placement]
    ConnectionRouting[DpsimTopologyConnectionRouting\nobstacles, ports and PiLine-aware orthogonal route selection]
    LayoutFinalizer[DpsimTopologyLayoutFinalizer\nroute/layout validation and normalized result construction]
    MeshedCore[DpsimTopologyMeshedCoreLayout\nBiconnected blocks and force refinement]
    Router[DpsimTopologyRouter\nblocked-cell encoding and orthogonal Manhattan/A* routing]
    SvgParser[DpsimTopologySvgParser\nSVG centers, tooltips and routes]
    Geometry[ComponentGeometry.h\nquarter-turn normalization, port-side rotation and axis rules]
    Adapter[SimulationAdapter / DpsimSimulationAdapter\ntemplate listing, C++ example registration, mode dispatch]
    CanvasAdapter[DpsimCanvasNetworkAdapter\ncanvas config → PF / DP network]
    InProcessCanvasAdapter[DpsimCanvasInProcessEmtAdapter\ncanvas config → in-process EMT network]
    CaseGen[DpsimEmt3CaseGenerator\ngenerated C++ source emission]
    Document[GuiControllerDocument + GuiEditHistoryState\nproject fingerprint, undo stack, snapshots and edit guards]
    ModelSelection[GuiControllerModel\nmode/template transitions and blank/starter setup]
    TopologyPreview[GuiControllerTopologyPreview\nasync C++ topology preview and cached-layout application]
    SimulationRun[GuiControllerSimulation\npreflight and async worker launch]
    SimulationCompletion[GuiControllerSimulationCompletion\nstale-run checks, result publication and failure reporting]
    Preflight[GuiSimulationPreflight\nconfiguration, validation and network translation]
    CimArchive[GuiCimArchiveImport\nCIM ZIP profile expansion and temporary-file lifetime]
    CimJob[GuiCimImportJob\nbackground RDF/XML reading and network conversion]
    CimExportJob[QtConcurrent snapshot export\nworker invocation of DpsimCimExporter]
    CppImport[GuiCppExampleImport\nregistered-source resolution and read-only source validation]
    CppExport[GuiCppExampleExport\nC++ source generation/copy, atomic output and optional integration]
    QMLBridge[QQmlContext context property: guiController\nQt signals notify QML; QML calls invokables]
    Entry -->|constructs and owns| Controller
    Entry -->|registers| QMLBridge
    Entry -->|dispatches post-startup verifier commands| QmlVerifier
    Entry -->|delegates a migrated command group| SimulationCommands
    Entry -->|dispatches --run-dp-ph3-ssn-smoke| Ph3SsnSmoke
    Entry -->|dispatches --run-canvas-pv-generator-smoke| PvGeneratorSmoke
    Entry -->|dispatches --run-canvas-multidomain-smoke| MultiDomainSmoke
    Entry -->|dispatches imported CIM run workflows| CimSimulation
    Entry -->|dispatches cache commands| CimLayoutCache
    Entry -->|dispatches symbol asset verification| SymbolAssets
    Entry -->|dispatches native EMT canvas verification| InProcessEmtVerifier
    Entry -->|delegates --run-case| RunCaseCommand
    Entry -->|delegates C++ example commands| CppExampleCommands
    CppExampleCommands -->|lists, previews and runs examples| Adapter
    CppExampleCommands -->|renders topology previews| Layout
    Layout --> InputBuilder
    Controller -->|coalesces requests and applies accepted result| LayoutResult
    InputBuilder --> GridLayout
    GridLayout --> Backbone
    Backbone -->|refines meshed cores| MeshedCore
    GridLayout --> BusLayout
    GridLayout --> ComponentPlacement
    ComponentPlacement --> SymbolGeometry
    GridLayout --> ConnectionRouting
    ConnectionRouting --> SymbolGeometry
    ConnectionRouting --> Router
    GridLayout --> LayoutFinalizer
    LayoutFinalizer --> SymbolGeometry
    GridLayout <-->|bus and component coordinates| GraphvizLayout
    RunCaseCommand -->|uses shared simulation adapter| Adapter
    Entry -->|dispatches test-only verifiers| StressVerifier
    Entry -->|dispatches test-only verifiers| DropVerifier
    Entry -->|dispatches test-only verifiers| PortVerifier
    Entry -->|dispatches test-only verifiers| UndoVerifier
    Entry -->|dispatches test-only verifiers| LoggingVerifier
    QmlVerifier -->|uses loaded controller and QML root| Controller
    QmlVerifier -->|inspects or drives| MainQML
    DropVerifier -->|queries model and drives QML interaction API| Controller
    DropVerifier -->|inspects live items and dispatches input| MainQML
    PortVerifier -->|queries model and dispatches canvas input| Controller
    PortVerifier -->|inspects live scene and invokes QML handlers| MainQML
    QMLBridge <--> MainQML
    MainQML --> ScheduledEvents
    ScheduledEvents -->|requests eligible event targets| QMLBridge
    QMLBridge --> Controller
    Controller --> Config
    Controller --> Workspace
    Controller --> OtherState
    Controller --> Document
    Controller --> ModelSelection
    Controller --> TopologyPreview
    Controller --> SimulationRun
    SimulationRun --> SimulationCompletion
    Controller --> Registry
    Controller --> Catalog
    Controller --> EventEditor
    Controller --> Validator
    Controller --> Layout
    Controller --> Geometry
    Controller --> Adapter
    Controller --> Preflight
    Controller --> CimArchive
    Controller --> CimJob
    Controller --> CimExportJob
  end

  subgraph SERVICES[Backend services — currently mostly source files/functions]
    ProjectIO[GuiProjectStore + GuiProjectDocument + GuiProjectAttachments\n.sim JSON/ZIP, schema, recovery and embedded results]
    Interchange[DpsimCimRdfReader / DpsimCimNetworkAdapter / DpsimCimExporter\nCIM/CGMES parsing, mapping and export]
    CppIntegration[DpsimCppExampleIntegration\nregistered C++ source and build integration]
    Library[NetworkLibraryStore\nsaved-network index, summaries and validation history]
    Settings[QSettings\nlogging and appearance preferences]
    ResultIO[GuiTimeSeriesCsvReader + DpsimNetworkResultReader + GuiCsvExport\nsolver CSV, display decimation, result projection and export]
    SignalNaming[DpsimNetworkSignalNaming\nsource-aware component and signal display names]
    SignalMetadata[GuiSignalMetadata\nshared solver-signal unit inference]
    Files[GuiPaths + filesystem\ncase data, generated source, logs, result CSV and plot snapshots]
    SvgProvider[SvgSymbolImageProvider\nQML image requests → SVG raster images]
    Layout
    Controller --> ProjectIO
    Controller --> Interchange
    Controller --> CppImport
    Controller --> CppExport
    CppImport --> CppIntegration
    CppExport --> CppIntegration
    Controller --> Library
    Library --> Settings
    ProjectIO --> Files
    Interchange --> Files
    CppImport --> Files
    CppExport --> Files
    Controller --> Settings
    Controller --> ResultIO
    ResultIO --> SignalNaming
    ResultIO --> SignalMetadata
    Controller --> Files
    MainQML -->|image://dpsim-symbols| SvgProvider
    SvgProvider --> Symbols
    Layout -->|layout and preview values| Controller
    GridLayout --> Geometry
    Layout -->|SVG input| SvgParser
    SvgParser -->|parsed topology| Layout
  end

  subgraph EXEC[Simulation execution — DPsim GUI adapter]
    Builtins[Built-in / imported network configuration]
    CaseSpec[DpsimNetworkCaseSpec\nconfiguration decoding and SI conversion]
    CaseValidation[DpsimNetworkCaseValidation\nelectrical, topology and event invariants]
    RunPolicy[DpsimNetworkRunPolicy\nmode, model-domain and event support validation]
    Runner[DpsimNetworkRunner\nshared run orchestration and domain delegation]
    PF[DpsimPowerFlow.cpp / PF builder\nsteady-state solution]
    Dynamic[Dynamic initialization\nPF solve seeds dynamic state]
    DP[DP path\nthree-phase SSN dynamic model assembly]
    EMT[EMT path\nthree-phase EMT model assembly]
    Canvas[emt3-canvas input]
    Generated[Generated EMT runner\nwrite source → build target → execute child process]
    CppExamples[Registered C++ example runner\nexecute example, preview topology, collect files/logs]
    Core[DPsim Core\nPF / DP / EMT models and solvers]
    CSV[Simulation CSV and log files]
    Builtins --> Adapter
    Adapter --> CaseSpec
    CaseSpec --> CaseValidation
    CaseValidation --> RunPolicy
    RunPolicy --> Runner
    Canvas --> CanvasAdapter
    Preflight --> CanvasAdapter
    Preflight --> InProcessCanvasAdapter
    Adapter --> InProcessCanvasAdapter
    CanvasAdapter -->|PF / DP network config| CaseSpec
    InProcessCanvasAdapter -->|supported EMT config| CaseSpec
    Adapter -->|unsupported in-process EMT case| CaseGen
    CaseGen --> Generated
    Adapter --> CppExamples
    Runner --> PF
    Runner --> Dynamic
    Dynamic --> DP
    Dynamic --> EMT
    PF --> Core
    DP --> Core
    EMT --> Core
    Generated --> Core
    Standalone --> Core
    Core --> CSV
    CSV --> ResultIO
    ResultIO -->|result maps, progress callback| Controller
    Controller -->|resultsChanged / progressChanged| MainQML
    MainQML --> PlotQML
  end

  subgraph EXT[Persistence and external interfaces]
    UserFiles[.sim / CGMES XML / C++ source files]
    Recovery[Recovery .sim and plot-run archive files]
    Demos[Bundled IEEE 9 / 39 / 118 data and layout cache]
    CPPExamples[Integrated C++ example manifest and executables]
    ProjectIO <--> UserFiles
    Interchange <--> UserFiles
    CppImport <--> UserFiles
    CppExport <--> UserFiles
    Files <--> Recovery
    Files --> Demos
    Adapter --> CPPExamples
    CppIntegration --> CPPExamples
  end

  classDef risk fill:#fff0d6,stroke:#a45b00,color:#3d2b12;
  class Controller,MainQML,Runner,CaseGen,Layout,Entry risk;
```

## Ownership and communication

- `main.cpp` constructs `GuiController`, registers it as the `guiController` QML context property, adds the SVG image provider, and loads `DPsim.Gui/Main`.
- `GuiController::m_model.configuration` is the authoritative mutable network/simulation configuration, grouped with its template identity and simulation mode in `GuiModelSessionState`. `Main.qml` binds `networkConfiguration` to `guiController.configuration`; edits go back through invokable controller methods. QML separately owns transient interaction state and mirrors the plot workspace, which is serialized through `workspaceState`.
- `GuiPaths` owns GUI data lookup plus the C++ example source, build-cache, and installed-tree search rules used by the controller. The same Qt path policy supports source/build-tree development and installed Linux/macOS layouts.
- The controller also owns mode/template selection, logging preferences, run state, progress, current results, undo snapshots, project/recovery state, and user-facing errors. Settings are persisted partly through `QSettings`, project state through `.sim` JSON/ZIP and recovery files, and plot runs through separate snapshots.
- Saved-network indexing and validation history are handled by `NetworkLibraryStore`, which receives Qt value data and persists through `QSettings`; the controller retains the QML-facing library query and combines built-in, saved, and current-import entries.
- Simulation input preparation is performed by `GuiSimulationPreflight`. C++ source resolution and export writing/integration are delegated to `GuiCppExampleImport` and `GuiCppExampleExport`; the controller still owns UI status, state transitions, and example registration notifications. `GuiCimArchiveImport` expands CIM profile ZIPs, and `GuiCimImportJob` performs RDF/XML reading and network conversion off the GUI thread for QML imports. The controller applies results only when the project revision still matches. `.sim` document/archive persistence is also handled by separate service classes.
- `SimulationAdapter` is a useful Qt-valued boundary: QML/controller code can submit a mode, template, and `QVariantMap` without exposing DPsim solver objects. The concrete adapter still performs file/process orchestration and dispatches to in-process or generated/standalone execution paths.
- No standalone `SystemTopologyRenderer` implementation is present in `gui/` at this revision. Topology layout is coordinated by `DpsimTopologyLayout` and calculated in `DpsimTopologyGridLayout`; canvas rendering and much of hit-testing/interaction live in `Main.qml` and QML canvas items, with SVG rasterization in `SvgSymbolImageProvider`.

## Execution paths

- **PF:** template or imported/canvas network configuration → adapter → `DpsimNetworkRunner` or the PF helper → DPsim Core power-flow models/solver → result maps. Canvas PF is translated by `DpsimCanvasNetworkAdapter` first.
- **DP:** network config → network runner → PF initialization → three-phase DP/SSN model assembly → DPsim Core → CSV extraction and result-map publication.
- **EMT:** network config → network runner/PF initialization → `DpsimNetworkEmtRunner` three-phase assembly and execution → shared CSV extraction and result-map publication. Canvas EMT uses `DpsimCanvasNetworkAdapter` for supported in-process translation; the development fallback can generate, compile, and run C++ through `DpsimEmt3CaseGenerator`.
- **Generated Canvas EMT:** `SimulationAdapter` delegates source compilation and child-process execution to `DpsimExternalSimulationRunner`.
- **Standalone C++ examples:** `SimulationAdapter` delegates registered-example executable lookup, process execution, preview workspace preparation, and topology extraction to `DpsimCppExampleRunner`. Imported examples that are not safely editable can be presented as read-only examples.

## Current structural risks

See [the architecture audit and staged plan](assessment-and-plan.md) for the sourced findings, baseline limits, and proposed work order.
