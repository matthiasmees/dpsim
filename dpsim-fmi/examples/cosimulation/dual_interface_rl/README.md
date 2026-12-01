# Dual-interface three-phase R-L test model

This deterministic FMI 3 model exposes both `ModelExchange` and
`CoSimulation` from one FMU. The continuous branch equation is
`L * di/dt = u - R*i`, with `R = 8 ohm` and `L = 20 mH`. In CS,
`doStep` integrates this equation exactly over each communication interval
while holding the input voltage constant.

The DPsim network uses a 2 ohm, 10 mH source impedance, a 100 ohm shunt load,
and the FMU branch connected at the PCC. The source is balanced 50 Hz, ramps
from zero to nominal over 10 ms, and applies a balanced 0.75 pu sag from 40 ms
through 60 ms. The same archive, initial conditions, network, simulation
duration and event times are used for both interfaces. CS is explicitly
coupled: DPsim stamps the last accepted FMU current and performs one `doStep`
with the previous PCC voltage per communication interval. Exact integration
inside the FMU does not make this explicit coupled scheme unconditionally
stable.

## Build the FMU and DPsim runner

From the repository root, configure a native build with FMI and examples
enabled (use the repository's normal dependency settings for the machine):

```sh
cmake -S . -B build-macos-fmi -DCMAKE_BUILD_TYPE=Release \
  -DWITH_FMI=ON -DDPSIM_BUILD_EXAMPLES=ON
cmake --build build-macos-fmi --target FMI_EMT_Ph3_DualInterfaceRL -j4
bash dpsim-fmi/examples/cosimulation/dual_interface_rl/build_fmu.sh \
  build-macos-fmi/dual-interface-rl-fmu
```

The script supports Linux `x86_64-linux`/`aarch64-linux` shared objects and
macOS `x86_64-darwin`/`aarch64-darwin` dynamic libraries. On Apple Silicon the
FMU contains `binaries/aarch64-darwin/ThreePhaseRL.dylib`; on Intel macOS it
contains `binaries/x86_64-darwin/ThreePhaseRL.dylib`. The platform directory
and extension are selected from the build host. Both FMI 3 interfaces use the
same `modelIdentifier` and binary within the archive.

The electrical ports are instantaneous volts and amperes in ABC phase order:
`u_a/u_b/u_c` are phase-to-neutral terminal voltage inputs, and
`i_a/i_b/i_c` are branch current outputs with positive current flowing from
the PCC into the grounded R-L load. `source_i` is logged in the source
component's own reference direction.

## Run the reproducible timestep sweep

Run from the repository root. The default sweep covers 20 us through 10 ms;
all step sizes land exactly on the ramp and sag event times and divide the
80 ms run duration.

```sh
python3 dpsim-fmi/examples/cosimulation/dual_interface_rl/run_sweep.py \
  --runner build-macos-fmi/dpsim-fmi/FMI_EMT_Ph3_DualInterfaceRL \
  --fmu build-macos-fmi/dual-interface-rl-fmu/ThreePhaseRL.fmu \
  --output build-macos-fmi/dual-interface-rl/results
```

The script keeps each ME and CS run separate. It records PCC voltages, FMU
branch currents, source currents, ME Newton iteration/residual values and the
CS `doStep` counter. It writes raw CSV traces, `summary.csv`, `metadata.json`,
and a waveform overlay (`waveforms.svg`) under the selected build directory.
The metadata includes the repository revision, FMU and FMU-source hashes,
host, compiler, timestep list, event schedule, criteria and reference step.

## Stability and accuracy definitions

A run is numerically classified as unstable if it fails, produces any
non-finite logged value, exceeds 150 A absolute phase current, or exceeds
920 V absolute phase-to-neutral PCC voltage. These bounds are approximately
three times the ideal 8 ohm branch peak current at 230 V RMS and twice the
nominal phase-voltage peak. A run within those bounds is not automatically
accurate. Accuracy is separately compared against the 20 us ME trace at
matching timestamps; `summary.csv` reports maximum and RMS current/voltage
differences and marks the result as within tolerance only when both normalized
RMS differences are at most 1% of the respective reference peak.

This is a bound-based classification for this specified test case, not a
proof of general numerical stability or a closed-form critical timestep.
The actual CS implementation integrates the branch exactly with held voltage,
but the coupled network is explicit. The measured transition is therefore
reported as a tested bracket and includes accuracy degradation separately.

## Current macOS result

The checked-in script was run on Apple Silicon with DPsim revision
`a41277808ef1f0df4bcb1290be65c66224863e40`, Apple clang 17.0.0,
80 ms stop time and timesteps 0.02, 0.05, 0.1, 0.25, 0.5, 1, 2.5, 5 and
10 ms. With the stated finite-value and physical bounds:

- ME stayed numerically bounded at every tested step through 10 ms. Its RMS
  error against the 20 us ME reference exceeded 1% at 0.25 ms and above, so
  boundedness at coarse steps should not be read as accuracy.
- Explicit CS stayed numerically bounded at 20, 50, 100 and 250 us. At
  250 us, current and voltage RMS errors were 1.81% and 1.63% of the fine ME
  reference peaks, respectively.
- Explicit CS exceeded the bounds at each tested step from 0.5 ms through
  10 ms. The first observed transition is bracketed by 0.25 and 0.5 ms; the
  continuous critical step has not been isolated.

The run products are reproducible from the command above and live under
`build-macos-fmi/dual-interface-rl/results/`. The independent MATLAB native
reference is retained for optional cross-checking, but the timestep sweep's
reference is the fine-step DPsim ME run on the same network.

Open `Results.ipynb` from the repository root to plot the summary metrics,
all-step waveforms, and representative stable/unstable traces from the saved
CSV files. The notebook analyzes existing run products and does not rerun the
sweep.
