# SSN component coverage audit

Initial audit of the three-phase physical components represented by the GUI's
blank-canvas palette (`gui/Emt3ComponentCatalog.cpp`) against Core models and
the current canvas runner. The full catalog contains 47 model entries, including
multiple implementations of the same physical device. The palette offers only
component kinds with registered three-phase SSN models in both DP and EMT; its
SSN model variants view does not expose conventional-only models. PF models in
the registry are used only for power-flow initialization. DP/EMT execution is
SSN-only. A visible block still does not by itself guarantee successful
initialization or numerical validation.

**Legend:** `Yes` means a matching Core class exists; `Partial` means a related
model or equivalent exists but is not the same physical representation;
`Missing` means no matching three-phase class was found in the audit; `n/a`
means the item is a topological object or not a single physical device. These
are model-availability findings, not a claim of validated GUI integration.

Scalar DC SSN coverage includes EMT and DP resistors, capacitors, inductors,
PiLines, current sources, Thevenin sources, constant-power loads, and switches.
The averaged DC/DC transformer is now also available in both domains as a
two-terminal SSN port, using the network model's primary/secondary ratio and
primary-referred series R/L. Its EMT component test checks winding currents
and power balance, and compares loaded secondary voltage/current with the exact
legacy single-phase secondary-referred source/resistor/load circuit. DP
component and DP/EMT GUI runner tests check analytical step-up operation; the
DP component suite now performs the same legacy-equivalent comparison. The EMT
DC component suite also compares the SSN Thevenin source's voltage and current
against the legacy ideal source with an explicit series resistor. DC generators
are still unsupported. The ENTSO-E SmallGrid HVDC archive now passes import,
PF, SP, DP, EMT, and logging checks. Its DC operating point is solved
separately from the AC network; the transient CIM converter is still an SSN
GFL equivalent, so this does not validate coupled converter/DC dynamics.

Three-phase synchronous-generator parity evidence was extended on 2026-12-08:
DP fourth-order, DP full-order, EMT fourth-order, and EMT full-order SSN
equations and terminal currents match legacy VBR equation references at the
tested operating states. The three prior checks report zero error at their
chosen operating points; the new EMT fourth-order check has a maximum error of
7.11e-14 and a finite-difference Jacobian error of 2.32e-7. Its legacy EMT VBR
reference lacks a stator-resistance parameter, so the parity fixture compares
the corresponding zero-resistance SSN configuration. The other Jacobian
checks have maximum scaled errors 2.1605e-7, 2.23937e-8, and 7.92007e-9.
Full-network transient parity and broader parameter-state sweeps remain
unverified.

DP SSN coverage in this audit and the GUI runner is three-phase only. Ph1 DP SSN
models are not a target requirement. Unsupported physical types remain in the
catalog for project migration and audit metadata, but are not offered in the
palette and are rejected by dynamic-run validation.

| Physical GUI type / current palette examples | PF model | DP SSN model | EMT SSN model | Supported modes / notes | Initialisation and validation |
|---|---|---|---|---|---|
| Bus | n/a (PF node) | n/a (DP node) | n/a (EMT node) | PF, DP, EMT network object | Existing canvas topology; verify on each assembled network |
| AC line / branch (`PiLine`, `RX line`, half-decoupling line) | `SP::Ph1::PiLine` or equivalent | `DP::Ph3::SSN::PiLine` | `EMT::Ph3::SSN::PiLine` for Pi RLC | The half-decoupling canvas kind now uses the shared lumped SSN PiLine realization in PF/SP, DP, and EMT so topology is retained across domains. It does not preserve the EMT travelling-wave delay; that remains a higher-fidelity model gap. | Canvas multi-domain smoke now runs and checks the half-decoupling branch in DP and EMT using its SSN PiLine equivalent |
| Transformer (conventional and SSN transformer entries) | `SP::Ph1::Transformer` | `DP::Ph3::SSN::Transformer` | `EMT::Ph3::SSN::Transformer` exists in Core | PF plus DP/EMT Ph3 SSN paths enable series winding resistance; the GUI-generated EMT case also enables it | Installed benchmark verifier compares low and finite resistance: secondary voltage changes 187.36→171.334 V in DP and 0.997685→0.91233 pu in EMT. Full transient parity against reference data remains open |
| Load (`PQ`, `RX`, SSN impedance) | `SP::Ph1::Load` or P/Q equivalent | `DP::Ph3::SSN::ImpedanceLoad` (PQ and RX entries are explicitly mapped to this fixed-impedance equivalent) | `EMT::Ph3::SSN::ImpedanceLoad` | DP preserves configured P/Q at the PF operating voltage using an impedance equivalent; off-nominal constant-power behavior is not represented | DP Ph3 GUI smoke verifies impedance-load execution and traces; editing and broader parity remain open |
| Resistor / shunt | `SP::Ph1::Shunt` or branch equivalent | `DP::Ph3::SSN::Resistor` | `EMT::Ph3::SSN::Resistor` | Balanced memoryless conductance SSN model; shunt conductance uses grounded connection | New model is registered; DP/EMT Ph3 smoke verifies traces. Branch and grounded shunt cases need fuller PF parity/loss coverage |
| Inductor | PF reactive shunt equivalent | `DP::Ph3::SSN::Inductor` | `EMT::Ph3::SSN::Inductor` | Matching three-phase SSN primitive in DP and EMT | Ph3 model passed 50 Hz and 60 Hz PF-to-DP/EMT parity; current error ≤ 4.0e-4 at 10 μs and 2.2e-7 at 5 μs. Balanced mutual coupling passed; GUI Ph3 smoke verifies inductor trace |
| Capacitor | PF reactive shunt equivalent | `DP::Ph3::SSN::Capacitor` | `EMT::Ph3::SSN::Capacitor` | Matching three-phase SSN primitive in DP and EMT | Ph3 model passed 50 Hz and 60 Hz PF-to-DP/EMT parity; current error ≤ 4.1e-4 at 10 μs and 7.1e-8 at 5 μs. Balanced and asymmetric mutual-coupling matrices pass all-phase DP/EMT current checks and first-cycle EMT waveform checks. DP initialization now derives current from the full capacitance matrix and initial phase voltages rather than a balanced bus-power estimate |
| Series RLC | `SP::Ph1::PiLine` equivalent at the configured nominal frequency | `DP::Ph3::SSN::Full_Serial_RLC` | `EMT::Ph3::SSN::Full_Serial_RLC` | PF maps the series RLC reactance to an equivalent inductance and omits shunt capacitance; the equivalent is specific to the PF frequency | Focused regression confirms capacitive and inductive net reactance at 50/60 Hz against a second RLC parameterization with identical complex series impedance; zero series capacitance is rejected |
| Switch | Closed/open PF branch equivalent | `DP::Ph3::SSN::Switch` | `EMT::Ph3::SSN::Switch` | Precomputed open/closed resistance ports using the MNA switch-state interface | Registered in the physical matrix and used by both dynamic assemblers. Core MNA variable-matrix recomputation now stamps switches and tracks status changes. The 80 ms DP/EMT induction-motor trip regression passes with 0.0172 rad/s end-speed difference |
| Synchronous generator (legacy orders plus SSN entry) | `SP::Ph1::SynchronGenerator` and selected PF models | `DP::Ph3::SSN::SynchronGenerator4Order` and `DP::Ph3::SSN::SynchronGeneratorFullOrder` | `EMT::Ph3::SSN::SynchronGenerator4Order` and `EMT::Ph3::SSN::SynchronGeneratorFullOrder` | SP uses `SP::Ph1::SSN::SynchronGenerator` as a positive-sequence algebraic P/Q port; DP/EMT use the fourth-order dynamic SSN machine by default and the full flux-winding model when complete subtransient data is available. The fourth-order transient d/q EMF states behind `x′d/x′q` implement VBR equations through nonlinear SSN current ports. Both SSN variants support optional first-order droop governor and turbine lag states, disabled by default. Legacy DP/EMT `SynchronGeneratorDQODE` components retain the multi-winding flux ODE outside SSN; legacy reduced-order VBR components are separate MNA implementations. | Canvas translation preserves SSN generator kind/parameters; PF/DP/EMT smoke checks frequency in Hz and rotor speed in pu. DP and EMT Jacobian checks cover the full-order flux-winding model and its optional governor/turbine states; fourth-order SSN generator Jacobian and governor checks also pass. Scheduled mechanical-power reference steps pass through the SSN models; the CIM regression verifies frequency traces for IEEE9/39/118. The latest full archive run passes 44 of 51 runnable cases; seven HVDC profiles remain unvalidated because their DC islands lack a positive DC-voltage setpoint. CIM importer maps linked `SynchronousMachineTimeConstantReactance` DY inertia, damping, stator resistance, synchronous/transient/subtransient reactances, and time constants into SSN parameters. Synthetic known-value EMT roundtrip passed. Real profiles without DY log missing fields and use built-in defaults. Direct transient parity against the legacy DQ ODE and broader CGMES dynamics-model/version coverage remain open |
| Grid-forming converter (SSN GFM and voltage-controlled VSI variants) | PF PV-generator equivalent | `DP::Ph3::SSN::GridFormingInverter` | `EMT::Ph3::SSN_GFM` | Ph3 SSN pair; DP initializes its voltage droop target from the PF operating point; DP and EMT log measured controller frequency in Hz, and the GUI Frequency result selects that SSN GFM trace instead of displaying configured nominal frequency | Focused 0.2 s DP/EMT P/Q-event parity passes (DP 5 μs, EMT 50 μs): baseline means are 4.984/0.796 kW/kvar (DP) and 5.002/0.784 kW/kvar (EMT); post-event P/Q and frequency agree within 24 W, 12 var and 0.00001 Hz. The IEEE39/118 network-benchmark verifier now also passes for added GFM components: the 0.1 s EMT traces contain 1,998 combined-RMS current samples (peaks 699/522 A) and a 15 MW active-power setpoint produces about 9.8/10.1 MW lower late-window mean power. DP RMS bus-voltage traces change by 0.0456/0.0371 V. These are short-window integration checks. A separate 2 s P-only trace still shows tracking/stability concerns: P falls below zero before returning to 1.81/4.43 kW near the end in DP/EMT, Q grows to about 89 kvar and frequency peaks near 51.77 Hz. A damping value of 100 still loses the operating point (late-window Q about −16 kvar); 500 keeps the 2 s response bounded (late-window P 5.14/5.20 kW, Q −2.45/−3.07 kvar, frequency near 50.001 Hz) but does not track the 10 kW reference. Disabling proportional Q-V droop (`reactiveDroopCutoffHz=0`) caused numerical runaway in both domains in the same 2 s test (power/frequency magnitudes reached 1e14 W / 6e4 Hz in DP and non-finite / 1e100 Hz in EMT). Latest feedback alignment filters terminal P/Q instead of internal capacitor P/Q and initializes from the same terminal measurement; the EMT Jacobian check, EMT load-step model test and focused 0.2 s DP/EMT event verifier pass. The 2 s P-only test still fails (tail P 4.06/4.23 kW, Q 68.98/68.97 kvar, frequency about 50.27 Hz in DP/EMT). Long-run GFM validation remains open |
| Grid-following converter (controller-based GFL and averaged state-space VSI variants) | PF P/Q injection equivalent | `DP::Ph3::SSN::GridFollowingInverter` for GFL; `DP::Ph3::AvVoltSourceInverterStateSpace` for state-space VSI | `EMT::Ph3::SSN_GFL` / `EMT::Ph3::SSN_GFL_Split` for GFL; `EMT::Ph3::AvVoltSourceInverterStateSpace` for state-space VSI | Both state-space classes inherit three-phase variable-matrix SSN bases and are selected through the central registry; both appear only as registered SSN variants under one physical palette type. State-space canvas components translate to PQ generators for PF initialization, then run in their registered DP/EMT models; scheduled active/reactive setpoint events update each model's references. | Installed DP/EMT GFL regression runs 1 s / 100,001 samples with active/reactive-power steps and a switch opening in the final 5 ms. Power remains below 20 kW and measured frequency stays within 45–55 Hz throughout. The 200–300 ms P means are 5.917/6.000 kW (DP/EMT); 400–440 ms Q means are 1.431/1.431 kvar. Late 800–900 ms P/Q means are 5.953/6.000 kW and 1.500/1.500 kvar. The GUI state-space variant passes a 50 ms PF-initialized DP/EMT smoke with finite P/Q traces and cross-domain means within 30%, plus the canvas event check verifies scheduled P and Q references change their respective output traces in both DP and EMT. Wider state-space parameter and long-run stability sweeps remain open |
| Induction motor | PF P/Q load equivalent | `DP::Ph3::SSN::InductionMotor` | `EMT::Ph3::SSN_InductionMotor` | Balanced positive-sequence DP model with stator/rotor flux envelopes, slip, and mechanical-speed state; zero and negative sequence are not modeled | The 80 ms DP/EMT switch-trip regression passes with 0.0172 rad/s end-speed difference. Wider parameter and operating-point sweeps remain open |
| Piecewise-linear inductor | `SP::Ph1::Shunt` using the unsaturated PF inductance | `SP::Ph1::SSN::PiecewiseLinearInductor` | `DP::Ph3::SSN::PiecewiseLinearInductor` | SP uses the fundamental describing-function admittance evaluated at the PF initial voltage; DP evaluates the nonlinear flux/current law with a fundamental describing function; EMT uses the time-domain piecewise flux characteristic. All three GUI runners share one validated breakpoint builder. | Existing DP/EMT canvas regression passes; SP primitive and runner checks compare the saturated fundamental admittance with an independent numerical reference and verify registry execution. Broader operating-point, timestep, and saturation-knee sweeps remain open |
| Grid/network injection | SP::Ph1::NetworkInjection | DP::Ph3::SSN::TheveninSource | EMT::Ph3::SSN::TheveninSource | Registered three-phase boundary source; other voltage-source variants are PF-only and rejected in DP/EMT | Installed GFL and IEEE39/IEEE118 PF/DP/EMT regressions pass through registry-selected PF initialization and SSN dynamic assembly |
| Current/controlled current source | SP `SSN::CurrentSource`; PF models generation as negative demand | `DP::Ph3::SSN::CurrentSource` | `EMT::Ph3::SSN::CurrentSource` | Both GUI current-source kinds use the matched SSN pair; positive P/Q means injection and PF sign matches DP/EMT initialization. Controlled sources accept scheduled P and Q references; EMT preserves oscillator continuity and refreshes the variable SSN output after a setpoint change | Dedicated 400 V source/PiLine fixture verifies the combined three-phase RMS current (1.274 A) against the analytic P/Q current and DP/EMT parity. Controlled-source P and Q step regressions verify that measured RMS current changes in both domains |
| Other controlled voltage-source variants | PF equivalents where supported | No matched Ph3 SSN model | No matched Ph3 SSN model | Not offered as a matched SSN physical palette type | Still rejected before dynamic assembly |

## Audit boundaries and next actions

- This is a physical-type summary of the current GUI catalog, not a claim that
  every one of its 47 model variants has been individually validated.
- `gui/ComponentModelRegistry.*` exposes the matrix entries as palette
  metadata and is the source of truth for primary physical palette types and
  groups. The GUI verifier checks the 14 unique physical types, coverage
  metadata, and that all registered DP SSN class names are Ph3. The palette
  filters out kinds without both DP and EMT SSN mappings, even in its variant
  view. The advanced palette adds only explicitly named SSN variants and the
  state-space inverter; legacy generator aliases that share the 4th-order SSN
  runner remain loadable in existing projects but are no longer offered as new
  blocks under misleading VBR/order labels. DP simulations
  now always build `PhaseType::ABC` nodes and use the Ph3 runner, even when the
  canvas has no SSN-mapped part; the former Ph1 fallback has been removed.
  Unsupported DP/EMT physical components fail validation rather than falling
  through to conventional dynamic models. DP/EMT canvas dispatch consults the
  registry for capacitor/inductor types; the explicit
  `ssn-pi-line`, `ssn-rlc`, and `ssn-impedance-load` kinds select their SSN
  implementations. The installed `--run-dp-ph3-ssn-smoke` passes for the DP
  SSN grid-following inverter, PiLine, impedance-load, capacitor, inductor,
  resistor, and scheduled events in both DP and EMT. IEEE39 and IEEE118 PF/DP/EMT benchmark
  checks pass, including EMT and DP load-step responses, EMT load-power
  setpoints, and switch-current changes. Both Ph3 SSN impedance-load models
  now update P/Q events through variable-admittance restamping. The in-process
  build-tree and installed in-process EMT canvas verifiers pass after removing
  their old conventional-source scenarios. The verifier exercises generated-
  executable progress only when run from the build tree. The installed multidomain
  EMT simulation matrix now also passes all seven scenarios after replacing
  its conventional fixtures with registered SSN source, PiLine, impedance
  load, switch, transformer, resistor, GFM, and synchronous-generator models;
  an unmapped legacy GFL is checked for explicit rejection. The installed multidomain
  smoke now runs a registry-supported SSN subset. Half-decoupling canvas lines
  use the shared SSN PiLine equivalent in SP, DP, and EMT; this retains the
  topology but does not model travelling-wave delay. The built-in IEEE9 dynamic path
  translates the benchmark topology through `DpsimIeee9NetworkAdapter` and the
  shared network adapter into the registered Ph3 SSN DP/EMT runner; it no longer
  uses the legacy Ph1 dynamic runner. The network-injection source now maps to
  DP and EMT three-phase SSN Thevenin boundary models. Single-phase SP canvas
  current sources now use the dedicated SSN fixed-current
  model (with P/Q converted at the connected bus nominal voltage), verified
  against the analytical source-resistance voltage rise. SP represents
  controlled current sources as their steady-state SSN current injection;
  time-varying controller behavior remains dynamic-domain-only. EMT
  assembly always constructs the registered SSN source and no longer contains
  conventional source or PQ/RX load fallbacks. Unsupported EMT events fail
  before assembly, while switch, SSN impedance-load P/Q, and converter
  setpoint events are wired. Both DP and EMT support GFL active/reactive
  setpoint events. Synchronous-generator mechanical-power events are now
  supported in both domains; the imported IEEE9/39/118 regression confirms
  their frequency traces change. The default GFL power-loop integral gain was
  reduced after a 50 ms test exposed divergence with its former value; the
  installed DP/EMT 50 ms regression now passes power-bound, setpoint-tracking,
  and cross-domain mean-power checks.
  The source uses a finite default boundary resistance of
  1 mΩ and starts from the PF source-bus voltage; focused DP/EMT source and
  multidomain and 80 ms motor-trip smoke runs pass. The editable-network runner
  now resolves model names through the registry for PF, DP, and EMT assembly
  and checks the selected class against its concrete builder before creating a
  component. Conditional two-terminal resistors use the explicit
  resistive-branch PF mapping; grounded resistors use the registered PF shunt
  equivalent. The registry's PF mappings for the grid source, GFL generator,
  and closed switch now match the classes used by the PF builder. The installed
  IEEE39/IEEE118 benchmark, GFL, and motor-trip regressions pass after this
  integration. The 2026-11-26 entry-point audit confirmed that the
  editable-canvas PF/DP/EMT adapters, IEEE39/IEEE118, CIM-import, and
  slack/PiLine/load workflows all route through `DpsimNetworkRunner`; its
  dynamic builders validate every component against a registered Ph3 SSN class
  before assembly. The built-in IEEE9 model uses `DpsimPowerFlow` for PF and
  `DpsimIeee9NetworkAdapter` to translate its base topology into the shared
  CaseSpec for DP/EMT; every dynamic component is checked against the
  registered Ph3 SSN model. The focused native IEEE9 verifier passes PF plus
  501-sample DP and EMT runs. The SP benchmark verifier now also passes IEEE9,
  IEEE39, and IEEE118 with finite positive voltage magnitudes at every bus;
  its transformer assembler normalizes winding orientation to keep the
  high-voltage winding as the reference side regardless of imported endpoint
  ordering.
  Generated conventional EMT code is a development-verification-only path,
  selected by a test flag and rejected in installed builds. Standalone C++
  sample programs remain a separate “As authored” execution feature and are
  outside the registry-backed editable-network workflow. This distinction
  preserves the existing C++ example feature without treating its source as a
  GUI-selected physical model. Broader numerical parameter sweeps and GFM
  long-run tracking checks remain open.
- The core generated [model availability reference](../docs/hugo/content/en/docs/Reference/model-availability.md)
  tracks class presence by domain. This matrix additionally distinguishes SSN
  models and current GUI initialization/execution paths.
- Add focused DP-versus-EMT tests for cross-phase coupled parameter matrices;
  three-phase frequency,
  timestep, steady-state and transient parity now have diagonal and balanced
  equal mutual-coupling coverage for SSN capacitors and inductors. The new
  `--ssn-asymmetric` case uses unequal diagonal and mutual terms, requires a
  measurable phase-magnitude spread, compares all three DP phase currents with
  EMT fundamental currents, and checks each phase's first-cycle EMT waveform.
  It exposed that the DP SSN capacitor initialized from total bus power rather
  than its coupled C matrix; DP now initializes its port current with
  `jωC·v_abc`, matching EMT. In the asymmetric case, maximum phase-current
  errors are 9.0e-7 for capacitance and 8.4e-7 for inductance, phase magnitude
  spreads are 18.1% and 30.8%, and first-cycle waveform checks pass. The
  existing
  `--ssn-coupled` regression passed with DP/EMT current errors below 8.1e-7 and
  first-cycle waveform deviations below 5.1e-7 A. Higher-order coupled
  multiport and GUI-edited arbitrary matrices remain outside this focused test.
- Continue numerical validation of the Ph3 DP SSN grid-forming and
  grid-following converter models. The GFL model is registered and runs for
  50 ms in both DP and EMT with a scheduled active-power setpoint. The
  20–30 ms active-power means are within 3% across domains and within 4% of
  the reference. A later reactive-power event produces a downward response
  in both domains with about 3% DP/EMT mean difference; settling, longer
  stability, and parameter sweeps remain open. The split-GFL GUI kind maps to
  the shared DP Ph3 SSN GFL implementation; it does not have a distinct split
  DP model. The induction-motor DP counterpart exists in Core, the registry,
  and canvas runner. Its 80 ms DP/EMT switch-trip regression passes with an
  end-of-run speed difference of 0.0172 rad/s; broader trajectory parity and
  operating-point sweeps remain open.
- The canvas PF, DP, and EMT assembly paths now resolve the selected model
  class through the registry, including EMT GFM, GFL, split-GFL, and synchronous
  generator builders. The installed German-locale IEEE39/IEEE118 benchmark
  verifier completed after this selection change, including generator-edit,
  load-step, setpoint, switch, and GFM checks. The load-step verifier now
  compares matched DP voltage-magnitude and EMT RMS-voltage traces against
  no-event baselines: measured responses were 0.001936/0.002232 pu for IEEE39
  and 0.005121/0.004876 pu for IEEE118, with zero pre-event deltas. This
  verifies network response, not reference-simulator waveform parity. The
  installed canvas UI verifier also passes, including fresh-launch idle state
  and separate Parameter Overview checks. The full audit of other simulation
  entry points, numerical coverage, release readiness, and remaining prompt
  criteria is still open; preserve legacy Core models and current canvas
  features while completing it.
- The result plot now exposes measured SSN generator frequency in Hz and rotor
  speed in pu. DP/EMT synchronous-generator models publish these values from
  their speed state, and EMT GFL/split-GFL PLL angular speed is converted to
  Hz while the original rad/s signal remains available. Generator phase
  currents now include A/B/C labels, allowing the waveform audit to select a
  real generator trace when a lightly loaded branch current has too little
  amplitude. Human-readable labels also cover rotor speed and induction-motor
  speed/slip. The installed DP/EMT GFL event smoke passes with 5,001 samples
  and finite 45–55 Hz traces; the installed PF/DP/EMT synchronous-generator
  smoke checks measured near-50 Hz initialization and rotor speed in pu. The
  installed synthetic CGMES DY fixture passes both DP and EMT with 401 samples,
  readable three-phase generator currents, mapped known DY parameters, and
  exact `.sim` restart/rerun comparisons. The installed UI verifier and
  IEEE39/IEEE118 PF/DP/EMT benchmark verifier also pass, including quantitative
  DP voltage-magnitude and EMT RMS-voltage responses to load steps. These checks
  do not establish reference-simulator transient parity.

## GUI GFM active-damping baseline follow-up

The shared GUI runner and generated C++ now default `activeDampingGain` to
`0.0`, matching the Core example's sign-cautious baseline. The diagnostic CLI
accepts `--gfm-active-damping=` and `--gfm-power-filter-cutoff-hz=` for explicit
experiments. Blank Canvas now exposes active damping and power-filter cutoff,
and rejects non-finite/negative damping and non-positive/non-finite cutoff
values in the editor, shared network preflight, and generator preflight for
both Blank Canvas and network generator configurations. The canvas UI verifier
checks that the settings are editable and emitted by C++ generation. At zero
active damping, the 0.2 s DP/EMT GFM parity check passes:
baseline P/Q means are 4.984/0.796 kW/kvar (DP) and 5.002/0.784 kW/kvar (EMT);
post-event values are 5.008/−0.365 and 5.025/−0.377 kW/kvar. The 2 s P-only
diagnostic still fails tracking and long-run stability: tail P/Q is
1.648 kW/69.658 kvar (DP) and 4.272 kW/69.973 kvar (EMT), with peak frequency
near 51.764 Hz. This default removes the unverified sign-sensitive gain from
normal GUI simulations; it does not resolve the GFM model's long-run response.

A shorter diagnostic run at 0.9 s (20 μs DP, 100 μs EMT, active-power step
only) reproduces the initial tracking failure before the later large excursions:
tail P is 4.394/4.272 kW and tail Q is −3.472/−4.007 kvar (DP/EMT), while
tail frequency is 50.219/50.223 Hz. The controller traces show tail filtered Q
near −3.216/−3.738 kvar with voltage magnitude still near 329 V in both
domains. This narrows the issue to the coupled active-power and reactive-power
response rather than an immediate voltage-magnitude collapse; the 2 s case
still shows the later large excursion and remains unresolved.

At this shorter step size, the internal controller angle moves from about
−0.011 rad at the 0.5 s event to 0.095, 0.222, 0.356, and 0.44 rad at 0.6,
0.7, 0.8, and 0.855 s, while measured P falls from about 5.02 kW to 3.29–3.54
kW. The DP bus phase-A angle stays near −0.01 rad, so the inverter-to-bus angle
grows to about 0.45 rad. This points to a power-angle/control interaction, but
does not alone prove a sign error because the controller's voltage and current
states evolve at the same time.

A temporary reversal of the DP swing-equation active-power error was also
rejected: in the same 0.9 s P-only case it reduced tail P to 3.69 kW and drove
tail Q to 5.15 kvar. The standard `P_reference − P_filtered` polarity is
restored; the observed phase response needs a deeper controller/model review.

A 1.0 s Q-only run isolates the other setpoint path: with the default droop,
the 0.75–0.95 s tail means remain about 0.798/0.799 kvar in DP and
0.644/0.645 kvar in EMT (baseline/event), so the DP trace does not yet show
the requested 2 kvar response. Raising the droop gain to 1.0 still leaves the
DP tail near 0.798 kvar. Disabling droop to exercise the integral controller
also fails the check and widens baseline DP/EMT P/Q parity. These runs show
that the existing event setter path is not enough to establish correct GFM
setpoint tracking; controller dynamics and their DP/EMT initialization still
need a focused fix.

## Focused passive regression

Build and run the PF-initialized DP/EMT parity cases from the repository root:

```sh
cmake --build build-gui --target EMT_DP_Ph3_Passive_PF_Init -j2
./build-gui/dpsim/examples/cxx/EMT_DP_Ph3_Passive_PF_Init --ssn-only
./build-gui/dpsim/examples/cxx/EMT_DP_Ph3_Passive_PF_Init --ssn-60hz
./build-gui/dpsim/examples/cxx/EMT_DP_Ph3_Passive_PF_Init --ssn-half-step
./build-gui/dpsim/examples/cxx/EMT_DP_Ph3_Passive_PF_Init --ssn-coupled
./build-gui/dpsim/examples/cxx/EMT_DP_Ph3_Passive_PF_Init --ssn-asymmetric
```

The 10 μs runs pass at 50 Hz and 60 Hz; the 5 μs run passes at 50 Hz. The
60 Hz current error is about 4e-4, below the case's 1e-3 limit. The tests check
PF voltage initialization, steady-state DP/EMT fundamental current and voltage,
first-cycle EMT current shape, and surrounding PiLine parity. This does not yet
validate higher-order coupled multiport models or user-edited arbitrary
matrices through the GUI simulation registry. The test run identifier includes
the process ID so parallel invocations do not collide in their CSV output.

## Incremental SSN implementation (2026-12-07)

Added standalone `SP::Ph1::SSN` resistor, inductor, capacitor, switch, and
series-RLC components plus a P/Q-derived impedance load on the existing
V-type/I-type state-space bases. The V-type base now supports affine state and
output offsets; `SP::Ph1::SSN::TheveninSource` models `i = (v - Vref)/R`,
`SP::Ph1::SSN::CurrentSource` models a constant terminal current, and
`SP::Ph1::SSN::PQInjection` converts configured P/Q at a nominal phasor voltage
to a constant bus-injection current with positive generation sign.
`SP::Ph1::SSN::PiLine` assembles a series SSN R/L branch and two SSN shunt C/G
branches on the existing composite MNA base. Affine source offsets are stamped
into the MNA right-hand side. The focused
`SP_Ph1_SSN_Primitives_Validation` executable compares passive admittances
with the legacy SP component parameterizations, checks invalid parameters,
checks the P/Q injection equation, and runs Thevenin/load and current-source/
load MNA circuits against analytic bus voltages. It also compares final bus
voltage and line current for a source/π-line/load network against the legacy SP
π-line model.

The editable canvas now has an `SP` mode backed by `DpsimNetworkSpRunner`.
It assembles the registered single-phase SSN sources, branches, passives,
switches, impedance loads, transformers, P/Q injections, and the averaged VSI
operating point on the same canvas topology and returns bus voltage magnitude
and angle profiles. The SP SSN transformer uses SSN leakage R/L branches, an
optional magnetizing branch, and the complex ideal turns-ratio constraint. Its
focused GUI runner verification checks a loaded two-bus transformer against the
legacy SP transformer result as well as a nominal-ratio operating point.
SP network runs now initialize all bus phasors from the sparse PF solution
before transient assembly. The focused SP benchmark verifier passes the
built-in IEEE9, IEEE39, and IEEE118 cases with finite positive voltage
magnitudes at all 9, 39, and 118 buses respectively. A low-to-high transformer
orientation fixture also passes, covering imported winding order normalization.
SP represents synchronous generators with a dedicated `SSN::SynchronGenerator`
positive-sequence algebraic P/Q port; GFL/GFM variants use the matching
`SSN::PQInjection` operating-point equivalent. Their controller and rotor
equations remain DP/EMT-only. Primitive validation compares the SP generator
port's terminal current and complex power with the P/Q injection equation, and
the GUI runner verifier checks its mapped single-phase operating point.

Added EMT DC SSN resistor, capacitor, inductor, and PiLine implementations on
the scalar DC SSN bases. `EMT_DC_SSN_Validation` compares source and passive
signs, analytic RC/RL responses, and PiLine steady-state and source-step
responses. Added a scalar affine SSN Thevenin source with a finite series
resistance, an ideal affine SSN current source, and a variable-conductance SSN
switch. Focused source/load tests compare source terminal values and power
signs against the existing source classes and check invalid parameters. The
switch test checks open and closed load current and verifies that an open
command during a run changes network current on the next step. The built-in
`EMT_DC_PiLine_SourceStep` example now uses SSN Thevenin, resistor, and PiLine
models and converges to the analytical final current and voltages within
2.4e-5 V and 2e-5 A. The editable GUI now exposes a separate `EMT-DC` mode
with a DC-tinted palette and a scalar runner for the registered Thevenin
source, PiLine, PQ constant-power load, current source, resistor, capacitor,
inductor, conductance shunt, and switch models. The constant-power load uses a
variable SSN tangent admittance and exposes its measured terminal power. The
core validation checks its operating point against the analytical quadratic
solution; the focused GUI verifier exercises canvas translation, registry
selection, and a source/PiLine/resistive-load/PQ-load/current-source circuit
against the analytical steady-state voltage. DC load setpoints and measured
terminal voltage/current use independent logging options; the GUI verifier
disables setpoint logging and confirms the measured active-power signal remains
available and matches the load’s 48 W operating point. Current-source
active-power setpoints are converted to current using the connected bus nominal voltage.
Impedance/RX loads, generators, and unsupported event types are explicitly
rejected by this initial DC runner. Two-winding transformers use the registered
DC SSN transformer model in both DP and EMT. Controlled current sources map
to the same scalar SSN current-source port; EMT-DC active-power setpoints are
converted to current using bus nominal voltage at event time. Scheduled DC EMT
switch events use the existing time-queue and variable-SSN switch update path.
The GUI runner verifier changes a controlled source and closes a bypass
mid-run, then checks the resulting analytical load-bus operating point. The ideal
DC voltage-source class remains non-SSN. A separate `DP-DC` scalar SSN path now
registers a finite-resistance Thevenin source, current source, resistor,
capacitor, inductor, constant-power load, and variable-conductance switch. DP
DC now has a reusable `DP::DC::SSN::PiLine` composite matching the EMT DC
composite, and the runner builds each line through that registered class. It
contains series R/L and endpoint shunt C/G SSN primitives, with the same
network configuration and DC palette tint used by EMT DC. The focused component
test checks analytic source/load, source/resistor, current-source/resistor, and
RL operating points (including parity with the legacy DP source/resistor
circuit). The DP SSN current source matches the legacy DP Ph1 current source
into a 10 Ω load. The DP DC transformer also matches an exact legacy single-phase
secondary-referred source/resistor/load equivalent at its loaded output. The DP
DC SSN capacitor matches a legacy single-phase RC circuit at one time constant.
The DP DC SSN inductor also matches the legacy DP Ph1 inductor in an RL step;
the legacy phasor model requires a small positive nominal frequency at
initialization, so that comparison uses 1 mHz and a 0.5 ms transient window.
The focused DP DC regression also checks the switch's closed and open currents,
an in-run closed-to-open transition, and a DC SSN PiLine's analytical
steady-state current and load voltage. The matching DP and EMT component
validation targets pass together.
The GUI verifier covers DP DC preflight, canvas translation, runner dispatch,
scalar log parsing, the final operating voltage, and a measured active-power
trace from a constant-power load; it also schedules a DP DC switch closure and
checks the resulting load-bus voltage change and a controlled current-source
power-reference step. The DP and EMT runner verifiers check a DC SSN transformer
against its analytical step-up voltage and confirm that the secondary-current
signal is present. Canvas network translation now honors a requested plot bus
when it exists instead of always selecting the slack bus. DC generators remain
unsupported; the network Thevenin source is the supported DC voltage boundary.
Broader standalone C++ example migration remains open.

## Mixed AC/DC MMC scope

The MATLAB point-to-point HVDC case is currently a three-phase EMT SSN model:
`EMT::Ph3::SSN_MMC` couples one ABC AC port with two real DC-pole ports. The
The upstream `feature/ssn-dc-hvdc` reference branch supplies the detailed EMT
MMC model. The GUI also registers an SSN DP MMC equivalent on a mixed-phase
AC/DC system; SP remains a single-phase AC phasor equivalent rather than an MMC
transient model. The Network Library
exposes a built-in `HVDC transmission line` case on the normal PF, SP, DP, and
EMT mode selector. It displays the AC and DC buses, MMC stations, and DC cables
on the canvas. PF/SP use the AC phasor equivalent with the solved DC operating
point; DP/EMT use the mixed AC/DC SSN MMC models. The original executable
remains separately listed as `HVDC transmission line · C++ reference` and
supports EMT only.

The case's hot-start initializer solves the balanced AC operating points with
the generic SP Newton power-flow solver, compares them with an independent
circuit Newton solution, then solves a resistive DC network with per-unit
nonlinear bus equations and couples current-dependent MMC losses until the AC
rectifier and DC network powers converge. A three-bus/two-branch DC regression
checks the multi-branch nodal solver against its analytical operating point.
The focused `validate_ssn_mmc_hvdc` run checks converter initial port balance,
cable KCL and DC power balance, and bounded 0.1 s EMT drift. The GUI runner
verifier also passes with 501 samples and 115 logged signals at 0.01 s. This
validates the reference EMT use case and its generic resistive DC initialization
primitive, not a reusable joint AC/DC power-flow service for arbitrary GUI
networks or mixed-domain DP/SP MMC dynamics.

For imported CIM converters, the AC power-flow role now follows the declared
VSC `qPccControl`: `voltagePcc` becomes PV, while other modes remain PQ. The
DC power flow also follows the active control enum: VSC `udc` and CSC
`dcVoltage` regulate the DC voltage; VSC/CSC `pPcc` use active-power controls,
and CSC `dcCurrent` uses `targetIdc` with rectifier/inverter direction. Explicit
P/current-control modes remain controlled modes even if a stale `targetUdc` is
present. Inputs without a control
enum retain the earlier setpoint inference for compatibility. The converter's
AC transient model remains the SSN GFL equivalent. The focused HVDC archive
verification exercises both control classes, solves four DC converter
stations with a maximum KCL residual of `4.3e-10 A`, and passes both runnable
profiles with complete voltage/current RMS and measured-power logging.

The DC canvas event editor now offers a network-source voltage setpoint in both
DP-DC and EMT-DC. The runner verifiers schedule a 48 V to 50 V step and check
the final resistive-load bus voltage against the corresponding circuit
equation.

The DP DC component regression also changes the SSN Thevenin source reference
during a run without rebuilding its port matrices. A 100 V to 110 V source step
drives the resistive-load bus from 90.909 V to 100 V, matching the analytical
operating points.

The shared network-case validator now permits a zero series inductance for a
line. Both DP and EMT DC SSN PiLine models omit the inductor and virtual node in
that case. The DP and EMT DC runner verifiers cover a pure-resistance line
against its analytic steady-state operating point. The core EMT DC SSN
validation also compares voltage and current from an RLC line against the
legacy `EMT::DC::PiLine`; both outputs match within 1e-8 in the reference
steady-state case.

## Ph3 SSN current-source regression

The focused GUI runner fixture assembles the current-source SSN implementations
in DP and EMT against the same PF operating point. For a 0.5 kW / 0.1 kvar
injection at 400 V, both return a combined three-phase current magnitude of
1.274 A, within 2% of the analytic value. The same check covers the controlled
current-source GUI kind and scheduled active/reactive power changes. The EMT
setpoint path preserves the live oscillator state across matrix parameter
updates and signals the MNA variable-component interface to refresh the SSN
output. In the 20 ms smoke, a 500 W/100 var source responds to a 1.5 kW active
power step and a later 1 kvar reactive-power step in both DP and EMT.

## Current cross-domain verification (2026-12-10)

After normalizing SP transformer winding orientation, the focused SP benchmark
verifier passes IEEE9, IEEE39, and IEEE118 with all bus voltage magnitudes in
range. The SP primitive suite, SP runner integration suite, DP-DC component
suite, EMT-DC component suite, SSN-only canvas multidomain smoke, and analytic
DP generator/EMT governor Jacobian checks also pass on the current GUI build.
The CIM importer now preserves each synchronous machine's imported voltage
target (`targetUpcc`, a linked voltage `RegulatingControl.targetValue`, or
`ratedU`) instead of replacing it with the voltage-zone base. If the CIM
profile supplies none of those values, the connected zone base provides a
valid 1 pu fallback. This corrected IEEE39 bus 36 and IEEE118 bus 76 from 1.0 pu
to their reference targets, and all three IEEE9/39/118 MATPOWER PF reference
checks now pass. CIM import and PF-initialized DP/EMT checks also pass for all
three cases after this change. The latest full ENTSO-E archive sweep scanned 62
archives. Of the 51 profiles classified as runnable, 44 passed import, layout,
PF, DP, EMT, and logging checks; 11 support-only profiles imported and laid
out. Seven FullGrid and MicroGrid T2 HVDC profiles remain explicitly
unvalidated because their DC islands lack a positive DC-voltage-controller
setpoint. All five MicroGrid T3 profiles now pass with CSC `dcCurrent`
setpoints interpreted in rectifier or inverter direction. The complete
SmallGrid HVDC archive passes its two runnable profiles and exercises both
voltage- and power-controlled modes. These results do not validate the MMC EMT
example as a general DP/SP or CIM transient converter implementation.
The blank-canvas EMT smoke exposed duplicate registrations of shared task
objects in the scheduler input. `Scheduler::resolveDeps` now keeps one entry
per task pointer before constructing dependency edges, preventing false cycle
detection while preserving each task's single execution. The blank EMT and
multidomain canvas smoke checks both pass with this fix.
The focused SSN batch also passes after correcting two verifier sign
expectations: a positive current-source injection lowers slack generation, and
the GFL reactive-power setpoint test steps upward from 1.0 to 1.5 kvar.
Regular CTest invocations of the inverter setpoint-event verifier now use its
GFL-only path, so the GFL event regression remains part of the default GUI test
suite while the known-long-run GFM checks remain separately runnable. The
focused `dpsim-gui-inverter-setpoint-events` CTest passes and its registered
command explicitly includes `--skip-gfm`.
The focused DP and EMT synchronous-generator checks additionally perturb rotor
speed, governor power, and turbine power and verify the configured droop,
governor time constant, turbine lag, and mechanical-power contribution to the
swing equation. These optional equations leave the default steady operating
point unchanged.
The SP primitive validation also constructs the legacy power-flow synchronous
generator, reads its configured complex-power setpoint, and checks that the SP
SSN generator port injects the same P/Q at its nominal phasor voltage.
The canvas UI verifier passes its SSN palette, generated model, event, and
Network Library checks. The latest full ENTSO-E CIM archive verifier passes 44
of 51 runnable profiles across PF, SP, DP, EMT, and logging checks; 11
boundary/difference support profiles import and layout but correctly have no
standalone model to simulate. Seven FullGrid/MicroGrid T2 HVDC profiles remain
unvalidated because their DC islands provide no voltage-regulating converter
setpoint. The five T3 profiles with CSC current control now pass. This suite
scans 62 archives in total. IEEE9
also passes PF plus 501-sample DP and EMT runs, while the IEEE39/118 benchmark
verifier passes PF/DP/EMT checks for load/generator edits, GFM integration,
measured logging, and scheduled load/switch/setpoint events. Full-order VBR now has DP/EMT SSN models and focused GUI integration checks.
Long-run GFM tracking/stability, full-order transient parity against the
legacy DQ ODE, and DP DC generator coverage remain open.

## Full-order generator port audit and implementation (2026-12-08)

The legacy DP and EMT `SynchronGeneratorDQODE` classes both use
`Base::SynchronGenerator` flux matrices (`mFluxStateSpaceMat`,
`mOmegaFluxMat`, and `mFluxToCurrentMat`). Their electrical state vector has
`mNumDampingWindings + 7` flux states, followed by rotor angle and speed. The
legacy DP/EMT 4th-order VBR components are separate MNA implementations. The
new SSN full-order ports use the seven flux states required by the common
machine base, followed by rotor angle and speed. They preserve positive
sequence DP and instantaneous abc EMT behavior, PF-based initialization,
measured speed/frequency, and mechanical-power events. Analytic Jacobians and
shared DP/EMT network assembly pass. Direct transient parity against the
legacy DQ ODE remains open.

The latest macOS GUI build passes `--verify-sp-ph1-ssn-runner`, including the
loaded SP transformer comparison with the legacy SP transformer. The DP DC
component validation also passes. The 2-second GFM P-step diagnostic was
re-run on that build and still fails: the DP/EMT tail active power is about
3.97 kW against a 10 kW reference, tail reactive power is about 68.8 kvar, and
tail frequency is about 50.28 Hz. This confirms that long-run GFM behavior is
still a functional gap, not just missing validation.
