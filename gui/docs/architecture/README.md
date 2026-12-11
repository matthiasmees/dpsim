# GUI source architecture

The GUI is organized by feature. C++ interfaces live under
`include/dpsim-gui/`, and implementations live under the matching topic in
`src/`:

| Topic | Responsibility |
| --- | --- |
| `app` | Application startup, controller coordination, settings, and validation |
| `canvas` | Canvas geometry, topology, layout, and generated simulation cases |
| `catalog` | Component metadata and model-to-domain registrations |
| `cim` | CIM import, export, adaptation, and profile assessment |
| `cpp-import` | C++ example discovery, preview, import, and export |
| `examples` | Built-in example definitions |
| `parameters` | Component parameter editing and domain defaults |
| `projects` | `.sim` documents, attachments, and network library storage |
| `results` | Result signals, plotting data, and export |
| `simulation` | Simulation orchestration and domain runners |
| `tests` | Developer verifiers and standalone Qt test sources |

QML and JavaScript are grouped under `qml/` by app, canvas, dialogs,
parameters, and results. `assets/` contains the visual resources; `data/`
contains runtime data and symbol files.

## Adding a GUI component

`catalog/components.json` is the single declarative registration point for
component palette entries and their DPsim model names. Add one descriptor with
its stable `kind`, display `title`, palette `group`, terminal count, runnability,
and the model class names supported in PF, DP, EMT, SP, and DC domains. Set
`paletteEntry` to `true` for a block users can add to the canvas. Use
`paletteEntry: false` for an internal mapping that is needed by imported or
built-in networks but should not appear as a palette block.

The GUI reads this descriptor at runtime from a Qt resource that CMake embeds.
The palette, domain model lookup, and topology metadata therefore use one
record. Component-specific default parameter values remain in
`src/catalog/Emt3ComponentCatalog.cpp` until they can be expressed in a shared
parameter schema.

## Build discovery

`CMakeLists.txt` discovers C++ implementation and interface files recursively
under `src/` and `include/dpsim-gui/`; newly added files in those trees join the
application on the next configure. Standalone `*Tests.cpp` files are excluded
from the app target because they define their own test entry point, and are
listed by the dedicated test configuration in `cmake/GuiTests.cmake`.

QML files are discovered recursively and retain their original Qt resource
aliases, so the folder cleanup does not change import names or runtime
appearance.
