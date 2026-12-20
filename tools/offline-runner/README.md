# Offline runner

Feeds recorded signals through a real `Measurement` and writes what it
produces, so that two builds of the engine can be compared value for value.
Phase 1 uses it to show that porting to Qt 6 and CMake changes no result
(docs/PLAN.md §1.2).

| File | What it is |
|---|---|
| `main.cpp` | The runner. How a case runs without changing engine code is described at the top. |
| `fakeclient.cpp`, `fakeclient.h` | Stand-in for `audio::Client`, linked instead of the real one and its platform plugins. |
| `wavreader.cpp`, `wavreader.h` | Reads the 32-bit float WAV signals. |
| `make_signals.py` | Writes the signals and the calibration file; `--cases` rewrites `cases.json`. |
| `cases.json` | The 50 cases: signal, number of 80 ms ticks, ticks to capture, settings. |
| `parity.py` | Reduces a run to the committed form; checks signals; compares runs, bit for bit or per quantity. |
| `reference/qt5-linux-gcc13.json` | The Qt 5 reference: per case and capture, a SHA-256 of every output array, 16 sampled values of each, and the signals' hashes. |
| `qt5/offline-runner.pro` | Qt 5 build against the unported sources. |

## Signals

Python with numpy 2.5.5 and scipy 1.18.1 (the versions `tests/reference/generate.py`
used):

```sh
python3 -m venv /tmp/venv && /tmp/venv/bin/pip install numpy==2.5.5 scipy==1.18.1
/tmp/venv/bin/python3 tools/offline-runner/make_signals.py /tmp/signals
python3 tools/offline-runner/parity.py check-signals \
    tools/offline-runner/reference/qt5-linux-gcc13.json /tmp/signals
```

## Qt 5 reference build

The reference comes from the sources on branch `tests-ci`:

```sh
git worktree add --detach /tmp/qt5ref tests-ci
mkdir /tmp/build-runner-qt5 && cd /tmp/build-runner-qt5
/usr/lib/qt5/bin/qmake OSM_ROOT=/tmp/qt5ref <repo>/tools/offline-runner/qt5/offline-runner.pro
make -j4
./offline-runner --cases <repo>/tools/offline-runner/cases.json \
    --signals /tmp/signals --out /tmp/qt5.json --dump /tmp/qt5-dump
```

`--only <text>` runs the cases whose name contains the text. `--dump <dir>`
also writes every array, in full, to `<dir>/<case>.f32` (69 MB for all cases);
the run's JSON gives each array's offset.

## Qt 6 build

Part of the CMake build (target `offline-runner`):

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/<platform>
cmake --build build --target offline-runner
build/tools/offline-runner/offline-runner --cases tools/offline-runner/cases.json \
    --signals /tmp/signals --out /tmp/qt6.json --dump /tmp/qt6-dump
```

The Qt 5 project also builds v2's layout (`OSM_ROOT` pointing at a v2
checkout), but only up to the commit before the CMake port: from there the
engine uses Qt 6-only API (`Q_MOC_INCLUDE`).

On `v2` the engine has no singletons: the runner creates the
`audio::Client` (the fake) and passes it with the `GeneratorThread` to each
`Measurement`. An engine without `context/` (tests-ci) still finds them
through `getInstance()`; the Qt 5 project then defines
`OFFLINE_RUNNER_SINGLETONS`, and `main.cpp` and `fakeclient.cpp` use that
API.

## `.osm` fixtures

`--fixtures <dir>` runs two short measurements instead of the cases, builds a
session with every item type from them, and writes `session.osm`, `stored.osm`
and `equalizer.osm` the way the engine saves them, plus `roundtrip.json`.
`--check-fixtures <dir>` opens the files again and requires the recorded
round trip, bit for bit (tests/fixtures/osm-1.5.2/README.md). Built from
`tests-ci`, the runner writes OSM 1.5.2's files; the Qt 6 build checks that it
reads them the same way:

```sh
/tmp/build-runner-qt5/offline-runner --signals /tmp/signals --fixtures tests/fixtures/osm-1.5.2
build/tools/offline-runner/offline-runner --check-fixtures tests/fixtures/osm-1.5.2
```

## Comparing

```sh
# Bit for bit against the committed reference (Linux x86-64, GCC 13):
python3 tools/offline-runner/parity.py compare \
    tools/offline-runner/reference/qt5-linux-gcc13.json /tmp/qt6.json

# Another platform or compiler (macOS, Windows): per quantity, how far the
# sampled values are from the reference. Fails only on structural
# differences; the numbers are judged against the tests' tolerances
# (docs/DESIGN.md D28). CI writes this to the job summary.
python3 tools/offline-runner/parity.py report \
    tools/offline-runner/reference/qt5-linux-gcc13.json /tmp/qt6.json

# Where two dumped runs differ, array by array:
python3 tools/offline-runner/parity.py diff /tmp/qt5.json /tmp/qt5-dump /tmp/qt6.json /tmp/qt6-dump

# Rewrite the reference (only from a tests-ci build, and with approval:
# changing a reference value is changing an expectation):
python3 tools/offline-runner/parity.py reduce /tmp/qt5.json /tmp/signals \
    -o tools/offline-runner/reference/qt5-linux-gcc13.json
```

Bit-identical results need the same compiler and the same floating-point
flags as the reference: `-O2 -fno-fast-math`, GNU C++17, no FMA contraction.
The same Qt 5 code built with `-mfma -ffp-contract=fast` differs in 1390 of
the 1800 arrays.
