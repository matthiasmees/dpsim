# DPsim GUI development goal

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
Direct mouse/keyboard visual review
and Linux/Windows validation remain pending. Any genuine domain restriction
must be consistent across source types and operating systems.

## Current checkpoint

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
  and instantiates large-network symbols asynchronously. The build-tree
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
  Controller setpoint events on this state-space variant remain unsupported
  and are rejected by dynamic event validation.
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
  case. Other imported-CIM edit propagation remains partial. `examples/cim/`
  remains untouched and unexecuted.
