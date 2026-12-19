# Open Sound Meter tests

Automated tests for the measurement math: FFT, windows, averaging, coherence,
deconvolution, IIR filters, weighting curves, level meters and Leq, signal
generators, the FilterSource transfer functions, and the points-per-octave
band grouping. They exist so that refactoring (for example a Qt 6 port)
cannot silently change measurement results.

The tests use Qt Test, with one executable per area and a qmake `subdirs`
project. Each test compiles only the files under `src/` that it needs, so a
test failure points at a small amount of code. The tests need nothing beyond
the Qt modules the app already uses.

## Running

```sh
mkdir build-tests && cd build-tests
qmake ../tests/tests.pro
make -j4
make check                      # or: make -k check, to run every test after a failure
```

On Windows (MSVC), run qmake from an x64 Developer Command Prompt and use
`nmake` / `nmake check`. qmake defines `WIN64`, which enables the app's
Windows-only code, only when it detects an x64 MSVC environment.

To run one test, or one data row:

```sh
./tst_meter/tst_meter                          # one test executable
./tst_meter/tst_meter leqSteadyLevel           # one test function
./tst_meter/tst_meter "leqSteadyLevel:120 min" # one data row
```

On Linux CI, `QT_QPA_PLATFORM=offscreen` is set because some tests link QtGui.

`tst_threads::outputDeviceWhileChangingSettings` needs an audio output device
and skips itself when there is none (on Linux, `modprobe snd-dummy` provides
one). Music-Noise needs the app's `noises.qrc` resource. It is not linked by
default; add `CONFIG+=osm_music_noise` to the qmake call to include it.

## Layout

| Directory | Covers |
|---|---|
| `tst_fouriertransform` | `math/fouriertransform`: exact-bin cosine magnitude and phase, Parseval, round trip, single-channel/ultrafast paths, bin frequencies, DC removal, log (LFT) transform |
| `tst_windowfunction` | `math/windowfunction`: every window type against scipy coefficients, normalisation, gain |
| `tst_averaging` | `math/averaging`: mean, eviction at depth, depth changes, NaN handling (#138) |
| `tst_coherence` | `math/coherence`: identical and scaled inputs, independent noise against the null distribution, a known SNR |
| `tst_deconvolution` | `math/deconvolution`: delayed and scaled impulse, forward-transform reuse, NaN handling (#138) |
| `tst_iirfilters` | `math/biquad`, `bandpass`, `lowpassfilter`, `notch`: response against scipy |
| `tst_weighting` | `math/weighting`: A/B/C/Z against IEC 61672 / IEC 60651 tables with class 1 limits, plus a regression check against a model of OSM's own discretisation |
| `tst_meter` | `math/meter`, `leq`, `integration_tree`: mean square, peak, window shape, weighting, NaN, reset, Leq over every time window |
| `tst_generators` | pink (−3 dB/octave), white (flat), sine, sine sweep (exponential, covers its range, restarts) |
| `tst_filtersource` | `source/filtersource`: every filter type and order against scipy (#124), finiteness, impulse response |
| `tst_ppobands` | `chart/frequencybasedserieshelper`: points-per-octave band edges and bin counts (#134, see below) |
| `tst_threads` | generator threading as the app uses it, for ThreadSanitizer |
| `common/` | `common.pri` (shared qmake setup), `generator.pri`, `testutil.h` (independent double-precision FFT/DTFT/PSD helpers, reference loading, expected-failure macros), `threadutil.h` |
| `reference/` | `generate.py` and the JSON reference data it writes |

## Reference data

`reference/generate.py` uses numpy and scipy to write the expected values to
`reference/*.json`. The JSON files are committed, so running the tests never
needs Python. The script documents how each value is derived. Values come
from an independent route (scipy, the standards' tables and closed forms,
analytic statistics). Where a value instead characterises OSM's current
behaviour (to catch unintended changes), the script and the test say so.

Re-run the script from the repository root only when an expectation must
change, and review the diff: a changed reference value is a changed
expectation. The script is deterministic, so re-running it without changes
rewrites identical files.

```sh
python3 -m venv venv && venv/bin/pip install numpy scipy
venv/bin/python -I tests/reference/generate.py
```

## Tolerances

Every comparison states its tolerance and why, in a comment next to it.
There are three kinds:

* **Derived from float32 arithmetic.** OSM computes in `float`. Where the
  error of an algorithm can be bounded (for example `(N + log2 N) · 2⁻²⁴ ·
  max|x|` per FFT bin) or measured by emulating OSM's float32 recursion in
  the generator script (IIR filters, weighting), that bound is the tolerance,
  usually with a factor of 2.
* **Statistical.** For noise (generators, coherence of independent signals),
  the tolerance is a stated number of standard deviations of the estimator,
  computed from the number of averages.
* **Requirements.** Where a float bound would be far looser than the actual
  error and would not catch a real regression (deconvolution, some meter
  checks), the tolerance is a stated requirement, for example ten times finer
  than OSM's 0.01 dB readout.

Do not loosen a tolerance to make a test pass. If a tolerance is wrong, fix
its derivation and explain the fix in the comment.

## Expected failures

A test that exposes a known bug is marked as an expected failure (Qt Test
`QEXPECT_FAIL`, reported as `XFAIL`). It is marked only where the bug
happens, and only for the check that fails. When the bug is fixed the check
reports `XPASS`, which Qt Test counts as a failure, so remove the marker in
the same change as the fix.

There are currently **no expected failures**. Every bug in the two tables
below was fixed in its own commit ("Fix #138: ...", "Fix U1: ..."), which
also removed its marker; the tests that exposed the bugs now guard against
regressions. The tables describe each bug as it was before its fix.

To mark a new bug:

* `QEXPECT_FAIL(dataIndex, "#NNN: ...", Continue)` for a tracked issue. If
  the bug is platform-specific, guard the marker with the same condition as
  the code (for example, #138 was marked only when `WIN64` was defined).
  Select markers by a rule derived from the cause, not from observed
  failures (as #124's rows were chosen from the order and corner frequency
  at which `|denominator|²` overflowed float).
* `OSM_EXPECT_FAIL_UNTRACKED(dataIndex, "Un")` (`common/testutil.h`) for a
  bug found while writing tests that has no issue number yet. Add it to the
  table below.

### Known issues (fixed)

| Issue | Where | Test | Platforms |
|---|---|---|---|
| #138 | `averaging.cpp` (2×), `deconvolution.cpp`, `measurement.cpp`: under `#ifdef WIN64`, NaN is tested with `x / 0.f != x` (true for NaN and every finite value) or `x / 0.f == x` (true only for ±inf) | `tst_averaging::nanIsSkippedOnAppend`, `nanLeavesWindowCleanly`; `tst_deconvolution::nanSampleIsReadAsZero` | Windows (MSVC x64) only. The `measurement.cpp` site is not covered (see "Not covered"). |
| #124 | `Complex::operator/` and `/=` divide by `|c|²` in float, which overflows once `|c| > 1.8e19`. In `FilterSource`, a Butterworth high-pass at 40 Hz, order 7–10, gives NaN in the passband (order 10: from 3.4 kHz). A low-pass returns 0 below about −386 dB. | `tst_filtersource::responseMatchesScipy` and `magnitudeIsFinite`, rows `ButterworthHPF … 40 Hz n7..n10` | all |
| #134 | The RTA and spectrum renderers summed the power of the bins in each points-per-octave band instead of averaging it. Since the fix a band shows the mean power of its bins: a flat spectrum reads the same at every PPO setting, but a pure tone reads 10·log10(bins in its band) lower than before and pink noise falls 3 dB per octave. | not testable here (see "Not covered") | all |

### Untracked findings (fixed)

| ID | Finding | Where | Test |
|---|---|---|---|
| U1 | FFT DC removal subtracts the windowed **sum** from every sample, not the mean. Bin 0 reads −(N−1)·mean instead of ~0, and an input with a DC offset is shifted by N·mean before the transform (float precision is lost in all bins). | `math/fouriertransform.cpp`, `fast()` | `tst_fouriertransform::dcRemovalZeroesDcBin` |
| U2 | Weighting gains are constants tuned at 48 kHz. At 1 kHz the curves read +0.62 (A), +0.83 (B), +0.88 dB (C) at 96 kHz, and about −0.15 to −0.17 dB at 44.1 kHz. B and C at 96 kHz are outside the class 1 limit (±0.7 dB at 1 kHz). | `math/weighting.cpp`, `updateCoefficients()` | `tst_weighting::conformance`, rows `B @96000`, `C @96000` |
| U3 | When the peak sample leaves the Meter window, the peak restarts from the newest sample instead of the largest sample still in the window, so the peak reads low. | `math/meter.cpp`, `add()` | `tst_meter::peakAfterPeakLeavesWindow` |
| U4 | `Circular::clear()` empties the vector, and `resize()` ends in `clear()`, so every `Circular` reads and writes past `size()`. This is undefined behaviour: ASan with `-D_GLIBCXX_SANITIZE_VECTOR` reports container-overflow in `Circular::replace()` on the first `Meter::add()`. After `Meter::reset()` the old samples are still in that storage and are subtracted again, so the level reads low (0 in the test) for one window. `Measurement` resets its meters on activation, error and reset. | `container/circular.h`, `math/meter.cpp` | `tst_meter::resetDiscardsHistory` |
| U5 | One NaN input sample puts NaN into the A/B/C weighting filter state; the meter then reads 0 until the sample rate is set again. | `math/meter.cpp`, `add()` | `tst_meter::nanDoesNotLatchWeightedMeter` |
| U6 | The Leq integration tree has 4096 leaves, but the longest and default time is 120 min (7200 s). Seconds 4097–7200 are dropped while the sum is still divided by 7200, so the level reads 2.45 dB low. | `math/leq.cpp` (tree depth 12) | `tst_meter::leqSteadyLevel`, row `120 min` |
| U7 | Bessel order 2 uses a corner normalisation of 4/3 instead of 1.3617. Orders 3–6 use the −3 dB-at-fc constants. | `source/filtersource.cpp`, `Bessel()` | `tst_filtersource::responseMatchesScipy`, Bessel order-2 rows |
| U8 | FilterSource puts the mirror of bin i at N−i−1 instead of N−i, so the impulse response has an error of about 0.4 % of its peak. Moving the mirror to N−i also requires writing the Nyquist bin: the transform runs in place, so an unwritten bin keeps a value from the previous update. | `source/filtersource.cpp`, `update()` | `tst_filtersource::impulseResponse` |
| U9 | Bessel high-pass substitutes s → 1/s, which divides by zero at 0 Hz (NaN in bin 0). | `source/filtersource.cpp`, `Bessel()` | `tst_filtersource::magnitudeIsFinite`, BesselHPF rows |
| U10 | With points per octave "off" (0), `iterate()` draws bin i's value centred on bin i+1 (one bin too high, 2.9 Hz at FFT14/48 kHz), and the last band ends at +inf (`powf(2, 1/0)`). | `chart/frequencybasedserieshelper.cpp` | `tst_ppobands::offModeCentresEachBin` |
| U11 | Data races in the generator: `GeneratorThread` fields (gain, frequencies, duration, polarity, type, enabled) are written in the generator thread and read directly by `Generator` (GUI thread) and by the audio callback. The same applies to `OutputDevice::m_gain` and the sine/sweep parameters read in `sample()`. | `generator/generatorthread.h`, `outputdevice.h`, `sinnoise.h`, `sinsweep.h` | reported by ThreadSanitizer on `tst_threads` (CI TSan job); no `QEXPECT_FAIL` |

Also noticed, not tested:

* `OpenSoundMeter.pro`: the Qt version guard `!isEqual(QT_MAJOR_VERSION, 5):lessThan(QT_MINOR_VERSION, 15)` is inverted. It errors on Qt 6.0–6.14 and accepts Qt 5.0–5.14.
* `windowfunction.cpp:94` returns without a value on one path (GCC: `-Wreturn-type`).
* The Exponential window's comment says −140 dB; its edge value is −60.8 dB.
* K weighting is not implemented: `Weighting::operator()` passes K through unchanged, and K is hidden in the UI (`tst_weighting::kIsNotImplemented` skips).

### Platform notes

* PinkNoise's LCG works on `unsigned long`, which is 32-bit on Windows and
  64-bit elsewhere, so the pink sequence differs by platform. Both are
  statistically fine, and the pink-noise tests are statistical.
* On ARM (Apple Silicon) the SIMD code uses NEON reciprocal square-root
  estimates. `tst_coherence` derives its tolerance from the estimate's
  precision on each platform.
* Homebrew's `qt@5` is deprecated and will be disabled on 2027-05-19. The
  macOS CI job will need another Qt 5 source after that, or the Qt 6 port.

## IEEE float division by zero

The UBSan build does not use `-fsanitize=float-divide-by-zero`, which Qt's
mkspec would otherwise add. Float division by zero is defined by IEEE 754
(±inf or NaN), and the code relies on it:

* `Complex::normalize()` of a zero value (NaN phase where |H| is 0 or underflows).
* `WindowFunction::setType()` before `setSize()` (0/0, overwritten by `setSize()`).
* the default `BandPass()` constructor (f = 0, fs = 0, NaN coefficients until set).

The job looks for real undefined behaviour instead (integer overflow, invalid
shifts, misaligned or null access, out-of-range enums and so on).

## Sanitizers

```sh
# Address + undefined behaviour sanitizers (whole suite)
qmake CONFIG+="debug sanitizer sanitize_address sanitize_undefined" ../tests/tests.pro
make -j4 && ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 make -k check
# optionally add DEFINES+=_GLIBCXX_SANITIZE_VECTOR to the qmake call: ASan then
# also checks std::vector accesses past size() (clean since the U4 fix)

# Thread sanitizer (generator and audio-client threading)
qmake CONFIG+="debug sanitizer sanitize_thread" ../tests/tests.pro
make -j4 sub-tst_generators sub-tst_threads
QT_NO_GLIB=1 TSAN_OPTIONS=ignore_noninstrumented_modules=1 make -C tst_threads check
```

UBSan reports are fatal (`-fno-sanitize-recover=undefined`).

Qt from distribution packages is not built with TSan, so TSan cannot see the
synchronisation inside libQt5Core (Qt 5's QMutex and QSemaphore use futexes
and Qt's own atomics). Without help, every queued call is reported as a race.
The tests handle this without a suppression file:

* `common/threadutil.h`: `osmtest::post()` and `runIn()` queue a functor as
  `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` does, and add a
  `std::mutex` hand-off that TSan can see. This models only the ordering
  Qt's queue already guarantees; races between a setter and other threads
  are still reported.
* `QT_NO_GLIB=1`: Qt's own event dispatcher instead of glib's (glib is not
  instrumented either).
* `TSAN_OPTIONS=ignore_noninstrumented_modules=1`: ignore `memcpy` and
  `eventfd` interceptors called from inside libQt5Core.

There is intentionally no `tsan.supp`. TSan matches a suppression against
every frame of both stacks, and every setter runs under Qt's event loop, so
an entry such as `race:libQt5Core` would also hide the real races (U11).
What TSan reports with this setup is in OSM code. Since the U11 fix it
reports nothing. The CI TSan job is still allowed to fail; make it required
(remove `allow_failure` from its matrix entry) once it has passed on CI.

## Not covered

* **#134 (band level).** The per-band reduction (the mean of `module²`
  since the #134 fix) happens in the renderers
  (`chart/opengl/rtaseriesrenderer.cpp`, `spectrogramseriesrenderer.cpp`,
  `chart/metal/rtaseriesnode.mm`, `spectrogramseriesnode.mm`), inside
  `collected` callbacks that need an OpenGL or Metal context.
  `tst_ppobands` covers what is testable: which bins go into which band, and
  the counts passed to `collected`. To test the level, the per-band
  reduction (sum or mean of `module²`) would need to move out of the
  renderers into a function such as
  `FrequencyBasedSeriesHelper::bandLevels(ppo) -> vector<{start, end, power}>`
  that the renderers draw from.
* **Measurement end to end** (a WAV file in, results out, no audio device).
  Not possible without `src/` changes: `Measurement`'s constructor uses
  application singletons and starts a timer thread, its input goes through
  a private `m_audioStream`, and `audio::Client` creates the platform
  plugins itself. Two small changes would make it possible: a file or null
  audio plugin that `audio::Client` can be given, and a `Measurement`
  constructor without the timer (or a `calculate()` callable from the test),
  fed from `WavFile`. This would also cover the `measurement.cpp` site of
  #138.
* The audio plugins themselves (ALSA, CoreAudio, WASAPI) beyond
  `tst_threads::outputDeviceWhileChangingSettings`, which needs a device.
