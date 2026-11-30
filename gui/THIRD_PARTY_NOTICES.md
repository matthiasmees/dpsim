# DPsim GUI third-party license inventory

This is a release inventory for the Qt GUI target, not a legal opinion or a
complete software bill of materials. Recheck the exact dependency versions and
their per-file licenses for every release package.

## DPsim

DPsim is distributed under MPL-2.0. The `DPsimGUI` install component installs
the repository `LICENSE` at `share/licenses/dpsim/LICENSE` and this inventory
beside it.

## Linux Qt and Graphviz runtime

The Linux GUI links to Qt Quick, Quick Controls, QML, Concurrent, Network,
Core and related Qt libraries, and to Graphviz `libgvc` and `libcgraph`.
The checked `~/.local/bin/dpsim-gui` uses dynamic shared-library dependencies;
`ldd` resolved these from the host system. The current DPsim GUI install
component does not bundle Qt or Graphviz binaries.

In the checked Linux environment, Qt 6.11.2 runtime packages advertise
`LGPL-3.0-only OR GPL-3.0-only WITH Qt-GPL-exception-1.0`; the Qt modules used
by this GUI are available under free software terms. The Qt licensing guide
describes the LGPL/GPL alternatives, source and notice requirements, and the
need to let users replace or relink Qt libraries: [Qt Licensing](https://doc.qt.io/qt-6/licensing.html),
[Qt LGPL obligations](https://www.qt.io/development/open-source-lgpl-obligations).
This dynamically linked install is suitable for development and local use; a
redistributed package still needs the exact Qt license texts, source offer or
source delivery, and relinking/replacement instructions required by the
selected Qt licensing option.

The checked Graphviz runtime is 15.1.1. Its host package metadata reports a
combined license expression (including EPL-1.0, CPL-1.0, BSD-3-Clause, MIT,
GPL-3.0-or-later, Apache-1.1 and LGPL-2.0-or-later components). Graphviz's
[upstream license page](https://www.graphviz.org/license/) describes the
upstream license change to EPL-2.0. Since the host package metadata and
upstream summary are not a per-file license map, a distributable package must
use the actual Graphviz package's license files and source records rather than
relying on this summary.

## Release checks still required

- Generate an SPDX or CycloneDX bill of materials from each release build,
  including transitive Qt, Graphviz, DPsim and solver dependencies.
- Verify license expressions and notices against the exact files shipped by
  each platform package; do not infer them from a package-wide expression.
- Include all applicable license texts and required source or written-offer
  details with redistributable bundles.
- Keep LGPL libraries replaceable and document how to rebuild/relink the GUI.
- Recheck Qt module availability and license conditions for the specific Qt
  version and platform. In particular, do not add a GPL-only module to a build
  without reviewing the resulting application license.
- Validate that the graphical installer and desktop package present the
  notices and source instructions to recipients.
