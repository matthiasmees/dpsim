# GUI icon handover

Branch: `codex/gui-mvp`.

The macOS Dock used to show a stale, oversized DPsim tile while the app was
running. The running process had been given a 512-point ICNS image; the pinned
tile uses Launch Services' 32-point app icon. The GUI now uses the Launch
Services icon for its AppKit Dock tile. The bundle icon was renamed to
`dpsim-dock-v2.icns` to refresh macOS icon caches, and the macOS deploy script
uses the same name. The existing dark PNG remains the Qt window icon.

`MacDockIcon.mm` and its AppKit link are enabled only on Apple builds, so this
change does not add an AppKit dependency to Linux. The GUI built with
`cmake --build build-macos-fmi --target dpsim-gui -j1`; the installed macOS app
was checked with `codesign --verify --deep --strict`. The Dock was visually
checked with DPsim both running and closed.

The separate, pre-existing edits in
`dpsim/examples/cxx/Imported/CMakeLists.txt` and
`dpsim/examples/cxx/Imported/ieeetest.cp.cpp` remain uncommitted and were not
included in the icon push.
