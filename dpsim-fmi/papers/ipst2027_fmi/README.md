# IPST 2027 FMI paper draft

This folder contains the IEEEtran manuscript and its reproducible TikZ/PGFPlots inputs. Every figure is a single-column `figure` float and is rendered as vector artwork by LaTeX. The IEEE39 single-line diagram is generated from the branch list in the runnable DPsim case and follows conventional benchmark schematic notation.

Build the manuscript with:

```sh
cd dpsim-fmi/papers/ipst2027_fmi
latexmk -pdf -interaction=nonstopmode -halt-on-error ipst2027_fmi.tex
```

Regenerate the figure data from the recorded runs before compiling with:

```sh
python3 prepare_figures.py
latexmk -pdf -interaction=nonstopmode -halt-on-error ipst2027_fmi.tex
```

The plotted results are copied from `build-macos-fmi/dual-interface-rl/results/` and `build-macos-fmi/ieee39-inverter/ieee39-inverter-macos-bus4-1000MW-5s-timestep-sweep/`; the plotting script does not rerun simulations. IEEE39 comparisons include matched native, ME, single-pass explicit CS, and rollback/Newton CS at each tested step. See the manuscript for criteria, measured results, and limitations. This remains a working paper pending coauthor review and additional validation.
