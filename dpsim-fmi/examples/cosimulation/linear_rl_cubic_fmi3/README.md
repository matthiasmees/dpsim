# Linear R-L benchmark for implicit cubic Hermite co-simulation

This benchmark is a focused implementation of the implicit cubic-Hermite
method from Acosta et al. It is separate from the imported inverter FMU and
leaves the existing benchmark FMUs unchanged.

The FMU represents a three-phase series R-L branch with `R = 0.1 ohm` and
`L = 20 uH`, in parallel with a `100 ohm` resistor to provide a linear
feedthrough term. Its Co-Simulation solver uses one RK4 macrostep and requests
FMI 3 intermediate input updates at each RK stage. This lets the test exercise
the continuous cubic input trajectory rather than held samples. DPsim's
network Newton loop supplies the endpoint voltage for output evaluation;
accepted terminal-voltage slopes are supplied analytically by the benchmark.
The source uses a smooth fourth-power startup envelope and the convergence
measurement stops before its 1 ms ramp transition, so the startup does not
dominate the method's asymptotic order.

Build the FMU and the DPsim runner from the repository root:

```sh
dpsim-fmi/examples/cosimulation/linear_rl_cubic_fmi3/sources/build_fmu.sh
cmake --build build --target FMI_EMT_Ph3_LinearRLCubic -j4
```

Run the paper-style coupling mode as:

```sh
build/dpsim-fmi/FMI_EMT_Ph3_LinearRLCubic \
  cs-hermite-paper /absolute/path/to/LinearRL3PhCubic.fmu 1e-6 0.0008
```

The convergence table bundled in `results/linear_cubic_convergence.csv` was
generated with the reproducible sweep below:

```sh
python3 dpsim-fmi/examples/cosimulation/linear_rl_cubic_fmi3/run_convergence.py \
  --runner build-macos-fmi-latest/dpsim-fmi/FMI_EMT_Ph3_LinearRLCubic \
  --fmu build-fmi-cosim/linear-rl-cubic-fmi3/LinearRL3PhCubic.fmu \
  --output dpsim-fmi/examples/cosimulation/linear_rl_cubic_fmi3/results/linear_cubic_convergence.csv
```

Use timestep values that divide the source ramp transition at `1 ms` for a
clean convergence sweep. The current source derivative changes there, so the
benchmark resets its Hermite support history at that point.

The fourth-order claim applies to the paper's linear systems under its
assumptions. In particular, this benchmark uses an exact endpoint-voltage
derivative; the generic importer falls back to accepted-value finite
differences unless a caller provides a derivative function.

This particular R-L network is stiff: its fourth-order convergence sweep is
bounded for 1–8 µs, while the peak current becomes unstable at 20 µs and above.
The measured peak-current ratios are recorded in
`results/linear_cubic_stability.csv`. The stable-range sweep supports
approximately fourth-order accuracy, but this implementation is not suitable
for the 20–100 µs timesteps used in the inverter study on this stiff network.

The separate IEEE39 runner also accepts `cs-acosta` with the FMI 3 inverter
FMU built by
`dpsim-fmi/examples/cosimulation/ieee39_inverter_intermediate/sources/build_fmu.sh`.
That run is a nonlinear extension check. The derivative is estimated from
accepted bus-voltage samples, and no fourth-order result is claimed for it.
