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
| `reference/qt5-linux-gcc13.json` | The Qt 5 reference: per case and capture, a SHA-256 of every output array, 16 sampled values of each, and the signals' hashes. Made from branch `fixes` (below). |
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

The reference comes from the sources on branch `fixes`: OSM 1.5.2 as on
`tests-ci`, plus the 14 approved fixes (see "Reference history" below). The
`.osm` fixtures come from `tests-ci` itself, since they must be OSM 1.5.2's.

```sh
git worktree add --detach /tmp/qt5ref fixes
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

# Rewrite the reference (only from a Qt 5 build of `fixes`, and with approval:
# changing a reference value is changing an expectation):
python3 tools/offline-runner/parity.py reduce /tmp/qt5.json /tmp/signals \
    -o tools/offline-runner/reference/qt5-linux-gcc13.json
```

Bit-identical results need the same compiler and the same floating-point
flags as the reference: `-O2 -fno-fast-math`, GNU C++17, no FMA contraction.
The same Qt 5 code built with `-mfma -ffp-contract=fast` differs in 1390 of
the 1800 arrays.

## Reference history

1. **OSM 1.5.2** (`tests-ci`, 8091474). The Phase 1 port was compared with
   it: the Qt 6 engine on `v2`, before `fixes` was merged, was bit-identical
   in all 50 cases and 1800 arrays.
2. **OSM 1.5.2 with the 14 approved fixes** (`fixes`, 27a0e84), since the
   merge into `v2`. The Qt 6 engine with the fixes merged is bit-identical
   to it. To see which fix changes what, each fix commit was built with the
   Qt 5 project and run in turn; four of them change the runner's output,
   and none changes a delay estimate:

   | Fix | Arrays that change (of 1800) | What moves |
   |---|---:|---|
   | #124 complex division | 142, `impulseValue` only | The deconvolution's division rounds differently: at most 1.1e-4, 0.4 % of the largest sampled value. |
   | U1 FFT DC removal | 1180, every quantity but `levels` | The 0 Hz bin is now about 0, so its coherence is NaN (0/0) where it was 1, and its magnitude and phase change. The other bins lose the precision the old N·mean offset cost: on unfiltered pink noise, between 20 Hz and 20 kHz, magnitude moves by at most 0.4 dB (FFT 2¹⁶, first capture) and coherence by at most 0.002. Bins with almost no energy (a sweep that has not reached them, a tone's empty bins, the stop band of an input filter) move by up to 29 dB; they are ratios of near-zero numbers. |
   | U2 weighting at every sample rate | 266: `levels` in every case (the weighted meters), and the spectrum of the 5 A-weighted-input cases | The curves were 0 dB at 1 kHz only at 48 kHz. Weighted levels move by up to 0.88 dB (C at 96 kHz); A-weighted-input magnitude by up to 0.014 dB on pink noise in the audio band. |
   | U3 meter peak | 88, `levels` only | Peak levels, by up to 18.8 dB: when the peak sample left the window, the old meter restarted from the newest sample and under-read; the new one keeps the largest sample still in the window. |

   #138 is Windows-only code. The other fixes change nothing the cases
   reach: FilterSource and the Bessel filters (U7–U9), the 120-minute Leq
   (U6), the meters' NaN and buffer handling (U4, U5), the chart banding
   (U10, #134) and thread safety (U11).


Later approved fixes on `v2` that change nothing the cases reach leave the
reference as it is, and `fixes` without them:

* **Fix 21** (U19, Union's Subtract and Diff phase). The runner's only union
  is the Diff in the fixture session, and a union saves its settings, not
  its data. A Qt 5 build of `fixes` with the fix applied gave all 1800
  arrays bit-identical to the reference.
