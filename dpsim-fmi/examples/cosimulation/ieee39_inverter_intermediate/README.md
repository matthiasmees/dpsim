# IEEE 39-bus inverter with FMI 3 intermediate inputs

This example packages the averaged bus-30 inverter as an FMI 3.0 Co-Simulation
FMU that supports `providesIntermediateUpdate`. The terminal-voltage inputs are
marked `intermediateUpdate="true"`. During `fmi3DoStep`, the FMU advances with
an internal step of 1 µs and requests updated inputs at each internal point.
An importer can therefore evaluate a continuous input trajectory during one
communication step instead of replaying several communication substeps.

Build the FMU with:

```sh
dpsim-fmi/examples/cosimulation/ieee39_inverter_intermediate/sources/build_fmu.sh
```

The FMU is written under `build-fmi-cosim/ieee39-inverter-intermediate-fmu/`.
The generic FMI importer supports this feature through
`CoSimulation::doStepInterpolated`; `CoSimulationSSN` uses its cubic Hermite
voltage trajectory when the imported FMU declares support. Other FMUs continue
to use the configured sampled-input path.

Build the paper-method runner with
`cmake --build build --target IEEE39_CubicAcosta`. It accepts `cs-acosta`,
which uses the two accepted voltage/slope supports and the implicit endpoint
output feedback from Acosta et al. With this nonlinear inverter FMU, slopes
are estimated from accepted DPsim voltages, and the FMU invokes its input
callback at 1 µs internal points. The resulting CSV comparison at 20, 50, and
100 µs against native DPsim and rollback-Newton Co-Simulation is in
`results/acosta_vs_rollback_newton_vs_native.csv` (0.2 s run, 100 MW load step
at bus 39 at 0.1 s).

Reproduce the table with:

```sh
python3 dpsim-fmi/examples/cosimulation/ieee39_inverter_intermediate/run_comparison.py \
  --runner build/dpsim-fmi/IEEE39_CubicAcosta \
  --fmu build-fmi-cosim/ieee39-inverter-intermediate-fmu/IEEE39AvgInverter.fmu \
  --output dpsim-fmi/examples/cosimulation/ieee39_inverter_intermediate/results/acosta_vs_rollback_newton_vs_native.csv
```

This nonlinear run is an extension experiment, not a fourth-order claim. The
paper's order analysis and validation cover linear systems; the inverter
results show that the method runs, but it does not consistently improve the
error at every timestep.
