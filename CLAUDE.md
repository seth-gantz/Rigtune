# CLAUDE.md

Branch `v2` builds [APP NAME]: a new desktop app for measuring and tuning sound systems. It runs on the measurement engine of Open Sound Meter 1.5.2 and has an all-new interface.

## Source of truth: `docs/`

Read the relevant document before working, and keep it current in the same change:

* `docs/PLAN.md`: phases, their status and acceptance criteria, and the open questions. Update the status table as phases progress.
* `docs/ARCHITECTURE.md`: what belongs in `engine/` and what in `app/`; the tangles T1–T27 and how each is resolved; the build.
* `docs/PARITY.md`: scope. Every old feature is marked v1, v1.1 or dropped.
* `docs/DESIGN.md`: screens, wording, shortcuts, colours, and the decision log D1….
* `tests/README.md`: the measurement test suite and its tolerances.

If code and docs disagree, fix one of them in the same commit. If a design choice is left open, take the simpler option, record it in DESIGN.md §19, and keep going.

## Rules

1. **Do not change the measurement math while porting.** If something has to change, show why with a test first and get approval.
   * Never loosen a tolerance to make a test pass.
   * Every tolerance states its justification.
   * Changing a reference value is changing an expectation.
2. **Do not push, publish releases, or download SDKs** (ASIO, Qt or others) **without asking.**
3. **`engine/` uses only Qt Core, Network and Gui** (for `QColor`): no Qt Quick, no QML. QML registration lives in the app.
4. **QML talks only to view models** (`app/viewmodels/`), never to engine classes.
5. **New QML lives in `app/ui/`.** The old `qml/` folder (on `tests-ci`, deleted on `v2` after Phase 4) shows which features existed; never copy code from it.
6. **Charts use the Qt Quick scene graph only:** geometry nodes and textures. No raw OpenGL or Metal renderers, and no QPainter for live charts.
7. **Branding.** Never show the Open Sound Meter name or logo in the interface or the installers. There are only two exceptions:
   * About's "Based on Open Sound Meter by Pavel Smokotnin", with a link to the original project;
   * naming the `.osm` file format (DESIGN.md D15).
8. **Licence: GPL-3.0-or-later.**
   * Files that came from OSM keep their copyright headers. Move a file with `git mv` in its own commit, before editing it.
   * New files get an SPDX header.
9. **No new compiler warnings.** `cmake/warnings-baseline.txt` lists the inherited ones per file; a file not listed allows none. Check a full build log with `cmake/check_warnings.py --compiler gcc <log>`, and lower a line when you fix one.
10. **`third_party/` holds unchanged third-party files** (for now the ASIO SDK subset). Never edit them; each folder's README says where they came from, their licence and how to update them.
11. **OSM 1.5.x `.osm` files must open.** Item types v1 cannot edit are shown and preserved on save.
12. **Stop after each phase** and report for review.

## Build and test

CMake ≥ 3.24 and Qt 6.12 (the qmake/Qt 5 build lives on `tests-ci` only):

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.12.1/gcc_64   # this machine
cmake --build build
ctest --test-dir build --output-on-failure        # Qt Test totals: tests/README.md
```

* Release flags must stay qmake's (`cmake/CompilerSettings.cmake`); results are compared bit for bit.
* Parity check after any engine change: `tools/offline-runner/README.md` (`parity.py compare` against `reference/qt5-linux-gcc13.json`).

Commit messages explain why, and end with the trailers the session asks for.
