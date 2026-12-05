# DPsim GUI architecture — AS-IS

Architecture map refreshed at `codex/gui-mvp` after extracting component-drop, component-port, layout stress, undo/redo, and other verification flows, and sharing quarter-turn and anchor geometry. The controller coalesces overlapping topology-layout requests, and `ComponentGeometry` supplies rotation, port-side, component-anchor, and busbar-anchor rules to QML and topology layout. `GfmParameterScaling` now owns physical scaling and controller tuning shared by DP and EMT network builders. Simulation preflight and C++ source import/export are now cohesive services, while the controller remains the application facade and owns UI-facing state transitions.
This diagram describes the checked-in implementation, not a proposed design.

```mermaid
flowchart TB
  subgraph FE[Frontend — Qt Quick]
    MainQML[Main.qml\nApplicationWindow, canvas, component editing, events, settings, dialogs, workspace]
    PlotQML[ResultPlot.qml\nCanvas-based traces, axes, zoom and hover]
    Units[EngineeringUnits.js]
    Symbols[SymbolImage.qml + SVG assets]
    QMLState[Ephemeral QML state\nselection, drag and wire previews, panels, plot tile layout]
    MainQML --> PlotQML
    MainQML --> Units
    MainQML --> Symbols
    MainQML <--> QMLState
  end

  subgraph APP[Application/controller layer — gui/]
    Entry[main.cpp\nQGuiApplication, startup, QML registration, CLI and verification dispatch]
    StressVerifier[LayoutZoomStressVerifier\ntest-only IEEE9/39/118 interaction stress and workflow]
    DropVerifier[ComponentDropVerifier\ntest-only palette search/drop, placement and drag-preview workflow]
    PortVerifier[ComponentPortConnectionVerifier\ntest-only blank-canvas and IEEE39 terminal/tap connection workflow]
    UndoVerifier[UndoRedoVerifier\ntest-only document, component, event and undo/redo workflow]
    LoggingVerifier[LoggingSettingsVerifier\ntest-only logging preference persistence]
    Controller[GuiController\nQ_PROPERTY / Q_INVOKABLE API, edit commands, lifecycle and coordination]
    Config[GuiController::m_configuration\ncanonical network and simulation configuration QVariantMap]
    Workspace[GuiController::m_workspaceState\nplot workspace snapshot]
    OtherState[Controller state\nmode, template, logging, results, errors, progress, undo, recovery, modified fingerprint]
    Registry[ComponentModelRegistry\ncomponent kind → PF / DP / EMT model names]
    Catalog[Emt3ComponentCatalog\ncanvas palette metadata]
    Validator[NetworkValidator\npreflight and domain validation]
    Layout[DpsimTopologyLayout\nGraphviz layout and rendered topology parsing]
    Geometry[ComponentGeometry.h\nquarter-turn normalization, port-side rotation and axis rules]
    Adapter[SimulationAdapter / DpsimSimulationAdapter\ntemplate listing, C++ example registration, mode dispatch]
    CaseGen[DpsimEmt3CaseGenerator\ncanvas config translation and C++ source generation]
    Preflight[GuiSimulationPreflight\nconfiguration, validation and network translation]
    CimArchive[GuiCimArchiveImport\nCIM ZIP profile expansion and temporary-file lifetime]
    CimJob[GuiCimImportJob\nbackground RDF/XML reading and network conversion]
    CimExportJob[QtConcurrent snapshot export\nworker invocation of DpsimCimExporter]
    CppImport[GuiCppExampleImport\nregistered-source resolution and read-only source validation]
    CppExport[GuiCppExampleExport\nC++ source generation/copy, atomic output and optional integration]
    QMLBridge[QQmlContext context property: guiController\nQt signals notify QML; QML calls invokables]
    Entry -->|constructs and owns| Controller
    Entry -->|registers| QMLBridge
    Entry -->|dispatches test-only verifiers| StressVerifier
    Entry -->|dispatches test-only verifiers| DropVerifier
    Entry -->|dispatches test-only verifiers| PortVerifier
    Entry -->|dispatches test-only verifiers| UndoVerifier
    Entry -->|dispatches test-only verifiers| LoggingVerifier
    DropVerifier -->|queries model and drives QML interaction API| Controller
    DropVerifier -->|inspects live items and dispatches input| MainQML
    PortVerifier -->|queries model and dispatches canvas input| Controller
    PortVerifier -->|inspects live scene and invokes QML handlers| MainQML
    QMLBridge <--> MainQML
    Controller --> Config
    Controller --> Workspace
    Controller --> OtherState
    Controller --> Registry
    Controller --> Catalog
    Controller --> Validator
    Controller --> Layout
    Controller --> Geometry
    Controller --> Adapter
    Controller --> CaseGen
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
    ResultIO[Result CSV reader, display decimation, result-map assembly\nin SimulationAdapter.cpp and DpsimNetworkRunner.cpp]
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
    Controller --> Files
    MainQML -->|image://dpsim-symbols| SvgProvider
    SvgProvider --> Symbols
    Layout -->|layout and preview values| Controller
    Layout --> Geometry
  end

  subgraph EXEC[Simulation execution — DPsim GUI adapter]
    Builtins[Built-in / imported network configuration]
    Runner[DpsimNetworkRunner\nparse config, assemble models, run, read CSV, build result QVariantMap]
    PF[DpsimPowerFlow.cpp / PF builder\nsteady-state solution]
    Dynamic[Dynamic initialization\nPF solve seeds dynamic state]
    DP[DP path\nthree-phase SSN dynamic model assembly]
    EMT[EMT path\nthree-phase EMT model assembly]
    Canvas[emt3-canvas input]
    Translation[DpsimEmt3CaseGenerator\ntoNetworkConfiguration / toInProcessEmtConfiguration]
    Generated[Generated C++ fallback\nwrite source → build generated target → execute child process]
    Standalone[Registered C++ example\nexecute example process and collect files/logs]
    Core[DPsim Core\nPF / DP / EMT models and solvers]
    CSV[Simulation CSV and log files]
    Builtins --> Adapter
    Adapter --> Runner
    Canvas --> Adapter
    Adapter --> Translation
    Translation -->|PF / DP network config| Runner
    Translation -->|supported EMT config| Runner
    Translation -->|unsupported in-process EMT case| CaseGen
    CaseGen --> Generated
    Adapter --> Standalone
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
- `GuiController::m_configuration` is the authoritative mutable network/configuration value. `Main.qml` binds `networkConfiguration` to `guiController.configuration`; edits go back through invokable controller methods. QML separately owns transient interaction state and mirrors the plot workspace, which is serialized through `workspaceState`.
- `GuiPaths` owns GUI data lookup plus the C++ example source, build-cache, and installed-tree search rules used by the controller. The same Qt path policy supports source/build-tree development and installed Linux/macOS layouts.
- The controller also owns mode/template selection, logging preferences, run state, progress, current results, undo snapshots, project/recovery state, and user-facing errors. Settings are persisted partly through `QSettings`, project state through `.sim` JSON/ZIP and recovery files, and plot runs through separate snapshots.
- Saved-network indexing and validation history are handled by `NetworkLibraryStore`, which receives Qt value data and persists through `QSettings`; the controller retains the QML-facing library query and combines built-in, saved, and current-import entries.
- Simulation input preparation is performed by `GuiSimulationPreflight`. C++ source resolution and export writing/integration are delegated to `GuiCppExampleImport` and `GuiCppExampleExport`; the controller still owns UI status, state transitions, and example registration notifications. `GuiCimArchiveImport` expands CIM profile ZIPs, and `GuiCimImportJob` performs RDF/XML reading and network conversion off the GUI thread for QML imports. The controller applies results only when the project revision still matches. `.sim` document/archive persistence is also handled by separate service classes.
- `SimulationAdapter` is a useful Qt-valued boundary: QML/controller code can submit a mode, template, and `QVariantMap` without exposing DPsim solver objects. The concrete adapter still performs file/process orchestration and dispatches to in-process or generated/standalone execution paths.
- No standalone `SystemTopologyRenderer` implementation is present in `gui/` at this revision. Topology layout is performed in `DpsimTopologyLayout`; canvas rendering and much of hit-testing/interaction live in `Main.qml` and QML canvas items, with SVG rasterization in `SvgSymbolImageProvider`.

## Execution paths

- **PF:** template or imported/canvas network configuration → adapter → `DpsimNetworkRunner` or the PF helper → DPsim Core power-flow models/solver → result maps. Canvas PF is translated by `DpsimEmt3CaseGenerator` first.
- **DP:** network config → network runner → PF initialization → three-phase DP/SSN model assembly → DPsim Core → CSV extraction and result-map publication.
- **EMT:** network config → network runner/PF initialization → `DpsimNetworkEmtRunner` three-phase assembly and execution → shared CSV extraction and result-map publication. Canvas EMT uses in-process translation when supported; the development fallback can generate, compile, and run C++.
- **Standalone C++ examples:** registered example metadata and executable are routed through the adapter's process path. Imported examples that are not safely editable can be presented as read-only examples.

## Current structural risks

See [the architecture audit and staged plan](assessment-and-plan.md) for the sourced findings, baseline limits, and proposed work order.
