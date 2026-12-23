# Open Sound Meter tests

Automated tests for the measurement math: FFT, windows, averaging, coherence,
deconvolution, IIR filters, weighting curves, level meters and Leq, signal
generators, the FilterSource transfer functions, and the points-per-octave
band grouping. They exist so that refactoring (for example a Qt 6 port)
cannot silently change measurement results.

The tests use Qt Test, with one executable per area, run by CTest. On
`tests-ci` each test compiled only the engine files it needed (qmake); on
`v2` each links the engine library, built once with the same flags. The tests
need nothing beyond the Qt modules the engine already uses.

On branch `v2` the engine files moved from `src/` to `engine/` (same paths
below it, except that `inputdevice`, `sourcelist` and `targettrace` went to
`engine/source/`, and `chart/frequencybasedserieshelper` became
`analysis/bands`). The file headers of the tests still name the `src/` paths
of `tests-ci`: the test code is not edited during the port, apart from
`tst_ppobands`' include line, and `tst_generators` and `tst_threads`
creating the `audio::Client` that `GeneratorThread` now takes (T23, T24).

## Running

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/<platform>
cmake --build build
ctest --test-dir build --output-on-failure
```

CTest counts executables. The suite's own numbers are Qt Test's per-function
totals; on `tests-ci` they are 418 pass, 33 expected failures (XFAIL),
2 skips. `v2` adds `tst_remoteapi` (5 pass), `tst_levels` (15 pass) and
`tst_context` (9 pass). Since the `fixes` branch was merged it has 447 pass,
no XFAIL and 2 skips (the 33 XFAIL lines were checks inside functions that
passed, so the pass count did not change). Phase 2 adds `tst_bandlevels`
(57 pass, 5 XFAIL for the open findings U14 and U15) and `tst_simulated`
(12 pass), and `tst_averaging` gains 3 (1 XFAIL, U16): 519 pass, 6 XFAIL,
2 skips. The charts add `tst_timecurves` (12 pass), `tst_chartgeometry`
(39 pass) and `tst_chartrender` (6 pass; it skips itself where Qt Quick has
no GPU backend, see below): 576 pass, 6 XFAIL, 2 skips. Phase 3 adds
`tst_inputmonitor` (8 pass), `tst_quality` (7 pass), `tst_setupthresholds`
(23 pass), `tst_viewmodels` (22 pass) and `tst_setupflow` (11 pass and
1 skip, its screenshot tour, below), and `tst_chartgeometry` gains 3 for the
crosshair readout (42 pass): 650 pass, 6 XFAIL, 3 skips. (The view models'
commit gave 627 for its step; 633 is right.) Phase 4 adds `tst_union`
(5 pass, 1 of them XFAIL, U19) and `tst_undo` (52 pass): 707 pass, 7 XFAIL,
3 skips. Compare adds 3 to `tst_viewmodels` (25 pass): 710 pass, 7 XFAIL,
3 skips. `.osm` files add `tst_osmfiles` (41 pass, 1 of them XFAIL, U20)
and 1 to `tst_setupflow` (12 pass, 1 skip): 752 pass, 8 XFAIL, 3 skips. The
SPL panel adds `tst_spl` (62 pass) and 1 to `tst_setupflow` (13 pass,
1 skip): 815 pass, 8 XFAIL, 3 skips. Presets add `tst_presets` (31 pass)
and 1 to `tst_setupflow` (14 pass, 1 skip): 847 pass, 8 XFAIL, 3 skips.
Import and export add `tst_import` (61 pass, 1 of them XFAIL, U22) and 1 to
`tst_setupflow` (15 pass, 1 skip): 909 pass, 9 XFAIL, 3 skips. The
accessibility pass adds 3 to `tst_viewmodels` (28 pass) and 1 to
`tst_setupflow` (16 pass, 1 skip): 913 pass, 9 XFAIL, 3 skips. CTest also
runs `check_contrast` (`cmake/check_contrast.py`, DESIGN.md §9.1), a script
rather than a Qt Test, so it adds nothing to these totals. Phase 3's gaps
add 2 to `tst_chartgeometry` (44 pass) and 1 to `tst_viewmodels` (29 pass):
916 pass, 9 XFAIL, 3 skips. The parity review's octave steps and wavelength
calculator add 2 to `tst_viewmodels` (31 pass): 918 pass, 9 XFAIL, 3 skips.
The plot settings add 1 to `tst_chartrender` (7 pass) and 1 to
`tst_setupflow` (17 pass, 1 skip): 920 pass, 9 XFAIL, 3 skips. The
device-lost banner and the window state add 2 to `tst_viewmodels` (33
pass): 922 pass, 9 XFAIL, 3 skips. The generator's settings add 1 to
`tst_viewmodels` (34 pass): 923 pass, 9 XFAIL, 3 skips. (`commands` now
also checks that no two commands share a key; it is one test function, so
the totals stay.) Fix 21 (U19) checks the phase for Subtract in each type
and for Diff, so `tst_union` has 8 pass and no XFAIL: 926 pass, 8 XFAIL,
3 skips. Fix 22 (U22) leaves `tst_import` at 61 pass, none of them XFAIL:
926 pass, 7 XFAIL, 3 skips. Phase 5 adds `test_about` to `tst_setupflow`
(18 pass, 1 skip): 927 pass, 7 XFAIL, 3 skips. The Driver choice (D80)
adds `setupDrivers` to `tst_viewmodels` (35 pass) and `test_driver` to
`tst_setupflow` (19 pass, 1 skip): 929 pass, 7 XFAIL, 3 skips. Both add a
second backend from `tests/common/namedplugin.h`. The test signal's output
(D84) adds `setupSignalFollowsTheInterface` to `tst_viewmodels` (36 pass),
with a computer's own backend whose speakers are the default output:
930 pass, 7 XFAIL, 3 skips.
`tst_simulated` and
`tst_inputmonitor` run the simulated interface in real time and take about
10 s each, `tst_viewmodels` about 45 s and `tst_setupflow` about 75 s;
`tst_spl` takes about 4 s and the others under 2 s each. The real-time
tests assume the engine keeps up with the audio: under ASan with a build
running alongside, `tst_viewmodels::playResetsAveragesAfterItsFade` once read
0.57 dB (its bound is 0.5 dB, as fewer frames were averaged) and then passed
three times on an idle machine. Run them on an otherwise idle machine.

```sh
for t in build/tests/tst_*; do "$t"; done | grep -E '^(Totals|XFAIL)'
```

On Windows (MSVC), configure from an x64 Developer Command Prompt. qmake used
to define `WIN64` for x64 MSVC, which enables the engine's Windows-only NaN
checks (#138); `cmake/CompilerSettings.cmake` defines it in the same case,
and `tst_averaging::win64MacroOnMsvcX64` fails if it is missing.

To run one test, or one data row:

```sh
build/tests/tst_meter                          # one test executable
build/tests/tst_meter leqSteadyLevel           # one test function
build/tests/tst_meter "leqSteadyLevel:120 min" # one data row
```

CTest sets `QT_QPA_PLATFORM=offscreen` because the tests link QtGui.
On Windows it also sets `QT_QPA_FONTDIR` to Windows' fonts folder: there
the offscreen platform reads fonts only from Qt's `lib/fonts`, which Qt no
longer ships, and without fonts the layout checks measure nothing.
`tst_chartrender` is the exception: it draws the charts in a window, which
needs a GPU backend of Qt Quick (OpenGL, Metal, Direct3D), and the offscreen
platform has only the software backend, which draws no charts. On Linux,
CTest runs it under `xvfb-run` when that is installed (Mesa's llvmpipe then
does the OpenGL); without a display it skips. CI sets `APP_REQUIRE_RHI=1`,
which turns that skip into a failure.

`tst_setupflow` is a Qt Quick Test (`tst_setupflow.qml`): the app's own
window, offscreen, with the simulated interface and its loopback, driven
through Setup with the mouse and with the keyboard alone. Its last function,
`test_zTour`, skips unless `SETUPFLOW_SCREENSHOTS` names a folder; then the
test saves Setup's steps and the workspace's main views there as PNG files.
Charts draw only with a GPU backend (as `tst_chartrender`), so take them
under a display:

```sh
SETUPFLOW_SCREENSHOTS=$PWD/shots xvfb-run -a -s "-screen 0 1600x1000x24" \
    env -u QT_QPA_PLATFORM build/tests/tst_setupflow
```

The window is 1280 × 860; `SETUPFLOW_SIZE=960x540` opens it at another
size, and `QT_SCALE_FACTOR` scales it, for the checks at the minimum size
and at 150 % and 200 % (DESIGN.md §17.3; give Xvfb a screen that holds the
scaled window).

`tst_threads::outputDeviceWhileChangingSettings` needs an audio output device
and skips itself when there is none (on Linux, `modprobe snd-dummy` provides
one). Music-Noise needs `audio/noises.qrc`, which is not linked (its licence
is open question 5 in docs/PLAN.md); no test uses it.

## Layout

| Directory | Covers |
|---|---|
| `tst_fouriertransform` | `math/fouriertransform`: exact-bin cosine magnitude and phase, Parseval, round trip, single-channel/ultrafast paths, bin frequencies, DC removal, log (LFT) transform |
| `tst_windowfunction` | `math/windowfunction`: every window type against scipy coefficients, normalisation, gain |
| `tst_averaging` | `math/averaging`: mean, eviction at depth, depth changes, NaN handling (#138); `math/bessellpf`, the LPF averaging: its gain at DC (U16) |
| `tst_coherence` | `math/coherence`: identical and scaled inputs, independent noise against the null distribution, a known SNR |
| `tst_deconvolution` | `math/deconvolution`: delayed and scaled impulse, forward-transform reuse, NaN handling (#138) |
| `tst_iirfilters` | `math/biquad`, `bandpass`, `lowpassfilter`, `notch`: response against scipy |
| `tst_weighting` | `math/weighting`: A/B/C/Z against IEC 61672 / IEC 60651 tables with class 1 limits, plus a regression check against a model of OSM's own discretisation |
| `tst_meter` | `math/meter`, `leq`, `integration_tree`: mean square, peak, window shape, weighting, NaN, reset, Leq over every time window |
| `tst_generators` | pink (−3 dB/octave), white (flat), sine, sine sweep (exponential, covers its range, restarts) |
| `tst_filtersource` | `source/filtersource`: every filter type and order against scipy (#124), finiteness, impulse response |
| `tst_ppobands` | `chart/frequencybasedserieshelper` (`analysis/bands` on `v2`): points-per-octave band edges and bin counts (#134, see below) |
| `tst_threads` | generator threading as the app uses it, for ThreadSanitizer |
| `tst_context` | `v2` only. `context/`: two engines share nothing, Measurements are made through their context (also when a session with groups is loaded), and messages from sources, groups and the generator reach the context once (ARCHITECTURE T6, T22–T24) |
| `tst_bandlevels` | `v2` only. `analysis/bandlevels`: the value of each band for every plotted quantity, against the mean of the band's bins (exact), OSM's group-delay expression (exact), a flat spectrum at every smoothing (#134), a constant phase, a pure delay (U14), the first group-delay band (U15), and no allocation once warmed up (ARCHITECTURE T19) |
| `tst_simulated` | `v2` only. `audio/plugins/simulated`: the test signal is deterministic for a seed in any block size, the reference is pink at its level, each mic is the reference delayed, filtered and scaled plus independent noise at its level; then through `engine::Context` and `Measurement` in real time (about 10 s): each delay found within one sample, each transfer function within 0.1 dB of its filter, and coherence following the noise |
| `tst_inputmonitor` | `v2` only. The audio additions T25 on the simulated interface (the device lists its rates, a new rate applies to streams opened afterwards, streams report their 256-frame blocks) and `monitor/InputMonitor`: silence when closed, the pink reference's Slow RMS and peak, the clip latch, and, through the loopback, a −20 dB sine from the generator read to 0.01 dB (about 8 s) |
| `tst_quality` | `v2` only. `analysis/quality`: the quality badge's number (D7), the mean coherence of the 1/3-octave bands from 100 Hz to 10 kHz, exactly against the bands' own values; no bands, NaN; the Good, Fair and Poor limits at and just past 90 % and 70 % |
| `tst_union` | `v2` only. `source/union`, the operation of Compare's difference trace (DESIGN.md §8): Subtract in the dB type gives magnitude A (dB) − magnitude B (dB) at every bin, within 10⁻⁵ dB; Diff gives its absolute value; the phase of A relative to B, in the Polar, dB and Power types, and its size for Diff, at every bin, within 4·10⁻⁷ rad (10⁻⁶ for Diff); it used to read mirrored where cos A + cos B < 0 (U19, fixed) |
| `tst_osmfiles` | `v2` only. `app/persistence/osmfile` and File ▸ Open and Export through the session view model (DESIGN.md §15, D67; ARCHITECTURE.md §6), over the files OSM 1.5.2 wrote (`fixtures/osm-1.5.2/`): every item type opens, groups as a flat list named with their group; a session exported as OSM 1.5, saved in the own format and opened again twice, and a snapshot and an equaliser opened into a session and exported, each compared with its fixture key by key and value by value with no tolerance: only a measurement's `active` (it opens stopped), its interface when that is missing (with §3's banner) and the snapshot phases the engine itself moves (U20, computed with the engine's `Complex::polar()` and `arg()`; on Linux equal to OSM 1.5.2's own `roundtrip.json`) may differ; snapshot and equaliser files add a trace as an undo step, with a new UUID if theirs is taken; Save never writes the `.osm` file; 29 damaged files, among them each value fuzzing found the engine loading unchecked, are refused with one plain message and a file from a newer version with its own, the open session staying and the log naming the value; unknown keys are ignored; and a snapshot's phase settling after one cycle (U20, 1 XFAIL) |
| `tst_setupthresholds` | `v2` only. `app/viewmodels/setupthresholds`: every row of the Setup level check (DESIGN.md §6.3, D48) at and 0.01 dB past each threshold, exactly |
| `tst_undo` | `v2` only. Undo and redo (DESIGN.md §14, D65) over the view models, with no audio: each of 41 commands (the Traces panel's, the measurement and snapshot Inspectors', calibration files included) undoes to the state before and redoes to the state after, twice, compared as the `.osm` JSON of every trace plus its panel state; a deleted measurement comes back as the same object, measuring, and its average reads it again; a step puts back only what it changed; step names in the Edit menu; merging (1 s from the last change, or until focus moves; a step merged back to its start is dropped); replaying records nothing; start, stop, pause, selection and layout are not steps; history ends on New session and Open; dropped steps release their deleted traces |
| `tst_viewmodels` | `v2` only. `app/viewmodels` over a real engine and the simulated interface with its loopback: the Traces panel's sections, order, colour slots, selection, averages and their dependents (§5.6, §9.2, D44); measurement settings (§5.4, D8) and the Averaging tooltip's settle times against the engine's filters (§5.4); which averages Play resets after its fade-in, and when (D63); session save and open, the last session, recovery after a crash (§3, §15); commands, palette and shortcut sheet (§11, §12); the status bar (§5.8, D47); Compare's choice of A and B, the dimming of the other traces and Before/After, and its difference trace, kept or not (§8, D66; the dimmed alpha within 1/65535, the step of QColor's 16-bit alpha); then in real time (about 30 s) Find delay with and without the signal (within one sample, D45; undo puts the old delay back, and a delay not found takes its step with it, §14), Play's reset on a flat mic (every band from 100 Hz to 10 kHz within 0.5 dB of 0 dB, 4 s after the fade; D63), and the Setup assistant's two paths with the room noise within 1.1 dB and each level verdict at least 2.6 dB from its threshold (§6); the plots' text summary, the meters' clipping text and the test signal's accessible text; the focus ring shown by a key press and hidden by a click; reduced motion as Qt reports it (§17, D71); the shortcut sheet as an A4 PDF, and the banner when it can't be written (§12, D72); the window's size, position and maximized or full-screen state saved and read back (§2); the device-lost banner: measuring stops, Reconnect starts it again once the interface is back and says it is not connected until then (§3, D75); the generator's eight signals without Music-Noise, each reaching the engine as its type, and the sweep duration and even-channel polarity reading back at once as asked; the sine's octave steps, at once however quickly they come and refused outside 1 Hz–24 kHz, and the wavelength calculator's conversions in metres and feet (§4, §11, D73; within 1e-12 relative of the hand-worked values, a division's rounding, far below the 4 digits shown) |
| `tst_setupflow` | `v2` only. The app's QML over the simulated interface (PLAN.md §3.2): both Setup paths; the level check's verdict and wording for each threshold row, with mics set 2 dB or more inside each band (the very-hot band is 2.9 dB wide, so its mic sits 0.7 dB inside); the delay found within one sample; after Finish, the workspace measuring with the signal playing and the transfer function within 0.5 dB of the simulated mic at 125 Hz, 1 kHz and 8 kHz; and Setup, Start/Stop, the test signal, a snapshot, the five F6 regions, the palette and the shortcut sheet with the keyboard alone; in Compare, the readout's difference row, and Esc cancelling a rename and unpinning the crosshair before it leaves Compare (D66); the default trace names not cut short in the Traces panel (D59); an OSM 1.5 session's group members named with their group, in full where there is room, and no quality badge on a trace without coherence (D67), and closing the window with unsaved changes asking first, Cancel keeping it open (§16.4); Calibrate SPL from step ③ of "Measure level and spectrum only" (the dialog over the sheet starts the measurement, Calibrate only once the reading is steady, one undo step), then the SPL panel's default tiles and level strip in dB SPL, a tile's popover, and after Undo dBFS with the banner (§7, §16.2, D68); a presets round (D69); File ▸ Import's "Which column is which?" with the file's first rows, an impulse imported as one step, the formats offered for export, and the plot image at twice the plot area with its legend shown only while it is taken, the pointer's crosshair left out and put back, and a pinned crosshair's readout clear of the legend (D70); every control that Tab reaches, or that has a control role, named, in Setup, each layout, the Inspector, the popovers, Compare, the SPL panel and the dialogs and menus, with the plots' summary and the announcements; the focus ring round each F6 region and gone after a click; and the field outlines in `fieldOutline` (§17, D71); the hover highlight from the magnitude plot's line, cleared off the line and out of the plot (§5.6, D72); the sine popover's octave buttons, and the wavelength calculator converting while typing and keeping the typed field's text (§4, §11, D73); the plot settings: phase rotation, the coherence threshold, the spectrogram's colours and Pause, the level plot's metric and Pause in its title, Set range… (and text that is not a number left alone), a two-finger pinch zooming around the fingers (the frequency between them within 2 px, a pixel of rounding per finger), the wheel zooming around the pointer (within 1 px, the pointer's rounding to a whole pixel) and Shift+wheel the Y axis, a double-click resetting both and leaving the crosshair pinned or not, where it was, layout presets keeping them, and every plot type's settings named (§5.2, D74) About (`test_about`): the icon loads, [Source code] is shown, and the notices open with the parts every build has and no ASIO text in a build without it (D21, D79). |
| `tst_spl` | `v2` only. `SplViewModel`, the SPL panel and Calibrate SPL (DESIGN.md §7, §16.2, D68): every tile's value is the engine's (`Analysis::currentLevel()`) for its meter, exactly, over a fake source with a distinct level per curve, time and kind; a Leq tile equals an engine `LeqMeter` fed the same seconds, exactly; titles, units and text as OSM wrote them (one decimal, U+2212, "—" and "−∞"), THD+N in percent (U21); peak hold, Reset, R and a new source; limits and the tile's accessible text; the tiles kept in settings and damaged settings giving the defaults; which measurement the panel follows; calibrated meaning a gain other than 0 dB, and a gain change restarting Leq; the steady rule (2 s within 1 dB; silence below −150 dBFS never steady); the dialog starting a stopped or paused measurement; the banner and the command; and, in real time (about 2 s), Calibrate as one undo step setting the gain OSM's `applyAutoGain()` sets, within 0.1 dB (the meter may take a block between two reads; in practice equal), and redo restoring it exactly |
| `tst_presets` | `v2` only. `PresetsViewModel` and `PresetStore` (DESIGN.md §13, D69), without audio: every comparison is exact, as presets copy settings and compute nothing. Default equals a new measurement and 1/12 octave; an analysis preset saves and loads the six settings and smoothing, as one undo step that leaves the smoothing; the button's match ignores the FIFO depth without FIFO and the low-pass frequency without low-pass, and prefers the preset saved or loaded last; Apply to all live measurements is one step and leaves snapshots alone. An I/O preset saves and loads inputs, delay, gain and reference gain (as the engine gives them back in dB), the calibration file and the outputs, as one step for the measurement; onto a new measurement, undone by removing it; without its interface, loading the rest with §3's banner; at start-up, with no step. Setup's preset applies its gain and reference gain. A layout preset restores the layout, the plots, the smoothing, the SPL tiles and the view state it was given, with no step. Names: built-in names refused in any case, replace on save, refuse on rename, unique suggestions. Manage presets: rename keeps the start-up preset and the layout picker's name, Duplicate (Default too), Delete. Import and export, a taken name getting " (2)"; a file that is not a preset refused. 15 damaged presets, one value each, refused on loading and importing with the banner. The palette's commands and their reasons |
| `tst_import` | `v2` only. File ▸ Import and Export ▸ Snapshot (DESIGN.md §15, D70), without audio. The engine's readers return what `SourceList::import()` adds, value for value, and read transfer functions by OSM 1.5's rules exactly (relative and absolute scale, "*", decimal commas, phase in degrees, missing coherence). The kind and separator guessed for 12 files: the app's own txt, csv, cal and frd, a mic calibration file, space- and `;`-separated files, impulses by sign or header, a header naming frequency, two evenly spaced columns (asked) and WAV; over 64 MiB refused. 24 WAV files: 6 read (float, PCM 16, 24 and 32, stereo, a chunk before the format) and 18 refused before the engine reads them, each for its reason; PCM 16 and stereo read exactly as the engine computes them. An import is one "Add 'name'" step, selected, with its own colour slot; "Which column is which?" gets the first rows and either answer reads. 10 files the plots can't show refused with one message and no step. Export offers each snapshot its formats (no WAV for an impulse whose sample spacing is 0); a typed extension wins. Text exports import back within the 6 significant digits `QTextStream` writes (5·10⁻⁶ of each value) plus the float roundings of each path, worked out in the test; WAV values exactly, and times within the running sum's worst case, 480.5 half-ulps of 10 ms (2.3·10⁻⁴ ms). No export names Open Sound Meter; txt's header names the app. The commands and their reasons. An impulse text file's header line is not a sample (U22, fixed) |
| `tst_timecurves` | `v2` only. `analysis/timecurves`: the impulse response (linear, log, normalised, with and without its DC offset) and the step response (each zero time) against copies of OSM's `ImpulseSeriesRenderer` and `StepSeriesRenderer` loops, exactly |
| `tst_chartgeometry` | `v2` only. `app/charts`, without a window: axis mapping, zoom and pan within the limits, ticks, number labels; OSM's spline through the bands (values exactly as OSM's `iterateForSpline`; coherence exactly from the fifth segment, U18) and its ends; strip width, mitre and bevel joins, degenerate joins between runs, decimation keeping each pixel column's envelope, premultiplied colour; phase wrap splitting, RTA bars, the time curves' view window, the spectrogram row; no allocation once the buffers have grown; the crosshair readout, as the values table reads, between bands, and as period and wavelength; the values table as text for Copy; where the hover highlight reads a line (the values table's reading, the phase rotated and wrapped, an RTA bar's top) and which trace it finds (within 6 px, nothing past, the one drawn on top of two), without a window (§5.6, D72) |
| `tst_chartrender` | `v2` only. The chart items in a window: a magnitude trace drawn where its value is and in its colour, the coherence fade's floor, the spectrogram's texture rows, its Pause (no rows while paused, none added for them on resuming) and a new dB range starting it again (D74), and the level history (which once drew nothing, ARCHITECTURE.md §5). No golden images |
| `tst_levels` | `v2` only. `analysis/levels`: the SPL meter values (RMS, peak, crest, gain, THD+N, delay, Leq, peak hold) and which source level each reads (ARCHITECTURE T20) |
| `tst_remoteapi` | `v2` only. `remote/`: every property of the classes the remote protocol sends or receives, with its JSON conversion and whether changes are published, against `remoteapi.txt` (ARCHITECTURE T15). `qt5/` builds the same test against `tests-ci`; both builds match the same file |
| `common/` | `testutil.h` (independent double-precision FFT/DTFT/PSD helpers, reference loading, expected-failure macros), `threadutil.h`, `allocationcounter.h` (replaces the global `operator new` and `delete` to count allocations; include it in one file per test executable) |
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

The only expected failures are those of the open findings U14, U15, U16
and U20 (5 rows of `tst_bandlevels`, 1 of `tst_averaging`, 1 of
`tst_osmfiles`). Every bug in the "fixed" tables below was fixed
in its own commit ("Fix #138: ...", "Fix U1: ..."), which also removed its
marker; the tests that exposed the bugs now guard against regressions. Those
tables describe each bug as it was before its fix.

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

### Untracked findings (open)

U14 and U15 are in OSM's plot renderers (tests-ci `src/chart/opengl/` and
`metal/`, which no test could reach), whose per-band expressions
`bandLevels()` keeps unchanged. U16 and U17 were found with `tst_simulated`,
the first test that runs a live audio thread into a Measurement. U18 is in
the same renderers, in what they draw rather than what they compute; the
charts do not reproduce it, so it is shown but not marked as an expected
failure (docs/PLAN.md question 17). U20 was found while comparing
`.osm` files after a round trip, U21 while writing the SPL panel's text
(the panel does not repeat U21, so it is shown but not marked). Each fix needs approval (CLAUDE.md rule 1).

| ID | Finding | Where | Test |
|---|---|---|---|
| U14 | Group delay with smoothing on: each band divides the change of the band means of the unwrapped phase by the change of the bands' **last**-bin frequencies, but a band's mean phase follows its **mean** frequency. A pure delay reads wrong: in wide bands (high frequencies) low by about (1 + 1/r) / 2 for the band ratio r = 2^(1/ppo), so 1 ms reads 0.897 ms at 1/3 octave and 0.972 ms at 1/12 (FFT 16384, 48 kHz); where a band holds one or a few bins (low frequencies, and more of the range at fine smoothing) the two steps differ by whole bins, and 1 ms reads anywhere from 0.75 to 1.5 ms between 20 Hz and 20 kHz. Smoothing off (one bin per band) is exact. Proposed fix: divide by the change of the bands' mean bin frequencies. | `analysis/bandlevels.cpp`, `GroupDelay` (OSM: `GroupDelaySeriesRenderer`, both renderers) | `tst_bandlevels::pureDelayReadsAsItsGroupDelay`, rows 3, 12 and 48 ppo |
| U15 | The first group-delay band reads its mean unwrapped phase over its last frequency, the phase delay modulo 2π, not the group delay. With an inverted polarity a pure 1 ms delay reads −41.7 ms there, and a 100 ms delay reads 14.7 ms (first bin, 11.7 Hz). The plot uses that band only as the first spline control point, so the curve's first drawn value is off by a sixth of that: with smoothing off below 20 Hz, at 1/3 octave from about 17 to 21 Hz. Proposed fix: the first band takes the second band's value. | as U14 | `tst_bandlevels::firstGroupDelayBandReadsItsGroupDelay` |
| U16 | The default LPF averaging (Bessel, 1/4 Hz) has a gain of 1.0017 at DC (+0.015 dB), so every LPF-averaged magnitude, module (RTA, spectrum) and impulse response reads that much high. Its five feedback coefficients sum to 1 − 2.4·10⁻⁴; rounding each to float moves that difference by 0.17 %, and the gain constant, taken from the decimal coefficients, no longer matches. The 1/2 Hz filter is off by +0.0003 dB, 1 Hz by less. Proposed fix: compute the gain constant from the float coefficients. | `math/bessellpf.h`, `setFrequency()` | `tst_averaging::lpfAveragingHasUnityGain`, row 1/4 Hz |
| U17 | `Measurement` shares fields between the GUI, timer and audio threads without synchronisation: `setActive()` writes `m_error` (under the data mutex) while `transform()` reads it (without); `updateAudio()` clears `m_audioStream` while `writeData()`, on the audio thread, checks it before taking the mutex; and `writeData()` reads the channel numbers, which the GUI can change while the stream runs. No result in the tests depends on it, but it is undefined behaviour, and the app changes these settings while measuring. Proposed fix: make `m_error` and the channel numbers atomic, and read `m_audioStream` only under the mutex. | `source/measurement.cpp` | reported by ThreadSanitizer on `tst_simulated` (5 reports; the test configures each Measurement while inactive, which avoids the channel race); not in the CI TSan job yet |
| U18 | OSM's frequency-plot renderers reset the coherence sum only once a segment is drawn, which first happens at band 3 (`iterateForSpline` resets the value for bands 0–2, but not the coherence). So bands 1, 2 and 3 each carry the running mean of the bands below them into their own, and the coherence fade of the first four spline segments (bands 0–3 to 3–6) follows those values instead of each band's coherence. Only the fade of the lowest segments is affected (up to 26 Hz at 1/12 octave and 42 Hz at 1/3 octave, FFT 16384, 48 kHz); the values drawn are not. The new charts fade by each band's mean coherence, from `bandLevels()`. Proposed: keep that. | OSM: `chart/opengl/*seriesrenderer.cpp`, `chart/metal/*seriesnode.mm` with `FrequencyBasedSeriesHelper::iterateForSpline` (`engine/analysis/bands.h` on `v2`) | `tst_chartgeometry::firstSegmentsFadeWithTheBandMeans`; `splineCoherenceIsOsmsAfterTheFirstFourSegments` shows the rest is OSM's exactly |
| U20 | A snapshot keeps each bin's phase as a unit vector of floats (`Complex::polar()`, cosf and sinf) and saves its angle (`arg()`, atan2f), so opening and saving a snapshot turns a phase x into atan2f(sinf(x), cosf(x)). That is often another float, an ulp or two away, and it does not settle: of 100 000 phases spread over ±π, 3 071 move again on the second cycle with glibc, 3 of them by 2 ulps. With `stored.osm`, 23 of 264 phases move on the first cycle, the same 23 OSM 1.5.2 moves (`roundtrip.json`). 2 ulps of π is 5·10⁻⁷ rad, far below anything a plot or readout shows, but a file opened and saved again many times drifts, and a compare of two saves of the same data finds differences. Proposed fix: keep the angle as read alongside the vector, and save it while the data is unchanged. Left for the v1.1 file work (docs/PLAN.md question 23). | `source/stored.cpp`, `fromJSON()` and `toJSON()` | `tst_osmfiles::snapshotPhaseSettles` |
| U21 | OSM's meter writes THD+N below 1 % as the percent times 1000 with "‰", 100 times the value: 0.5 % reads "500‰", which is 5 ‰. The value itself (`thdnPercent()`, `tst_levels`) is right. Settled by open question 21: the SPL panel writes the engine's percent, with two decimals below 1 % ("0.50 %", DESIGN.md D68). OSM's meter code is not in `v2`, so there is nothing to fix there. | OSM: `src/chart/meterplot.cpp`, `thdnValue()` (tests-ci); not in `v2`'s engine | `tst_spl::thdnInPercent` |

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
| U12 | `Measurement` never initialised `m_resetDelay`, which the first `transform()` reads in `updateDelay()`. UBSan reported "load of value 190, which is not a valid value for type 'bool'" when a session was opened. The offline runner's cases allocate the Measurement over zeroed memory, so their results never depended on it, and the fix initialises it to that value, `false`. | `source/measurement.cpp`, constructor | UBSan, `offline-runner --check-fixtures` (CI ASan+UBSan job) |
| U13 | `Windowing` never initialised `m_usedMode` and `m_resize`. The first `update()` reads `m_usedMode` in `resizeData()`; UBSan reported "load of value 3200171710, which is not a valid value for type 'Mode'" when a session was opened (it stopped at U12 before U12 was fixed). Valgrind found the same read when a Windowing is created, and nothing else in the engine when the runner writes or opens the fixtures. The first update resized anyway (`timeDomainSize()` is still 0), so no result depended on it; with `m_resize` initialised to `true` it still does. | `source/sourcewindowing.cpp`, constructor | UBSan, `offline-runner --check-fixtures` (CI ASan+UBSan job) |
| U19 | Union's Subtract and Diff in the Polar, dB and Power types (Vector subtracts the complex values instead) take the phase difference's cosine from the dot product of the two unit vectors, which is right, but its sign from sin A − sin B. That is the sign of sin(A − B) only when cos A + cos B > 0, so in the other bins, about half of them, the phase of A relative to B reads mirrored: −x for x. Compare's difference trace (DESIGN.md §8) and OSM's Subtract and Diff unions show it. In a bin whose cosine rounded past −1, the square root gave NaN and the phase read 0° for 180°. Fixed by fix 21 (docs/PLAN.md question 20): the phase is A · conj(B), normalised; every bin then reads right, within 7.9·10⁻⁸ rad for Subtract and 2.6·10⁻⁷ for Diff. | `source/union.cpp`, `calcPolar()`, `calcdB()` and `calcPower()` | `tst_union::subtractPhase`, rows for Subtract in each type and Diff |
| U22 | OSM's impulse text import keeps every line with two fields, numbers or not, where its transfer-function import skips a line whose frequency or level is not a number. A header line such as "Time (ms),Amplitude" becomes a first sample of 0 at 0 ms, ahead of the file's own first sample: a file that starts at a negative time no longer has its times in order, and a sample that isn't in the file joins the impulse response. Fixed by fix 22 (docs/PLAN.md question 22): a line whose first two fields are not numbers is skipped, as the transfer-function import does. | `source/sourcelist.cpp`, `readImpulse()` (OSM: `importImpulse()`) | `tst_import::impulseHeaderIsNotASample` |
| U23 | OSM's coherence uses `_mm_rsqrt_ps`, the SSE *approximate* reciprocal square root, twice per bin: `x·rsqrt(x)` for |Crm| and for √(Crr·Cmm). Intel documents its relative error only as ≤ 1.5 × 2⁻¹², and Intel and AMD processors return different bits, so coherence differs between CPUs by up to about 3 × 2⁻¹² (7.3·10⁻⁴) relative, with the same binary, compiler and C library. It is the only approximate instruction in the engine, and coherence the only quantity it touches. CI's first parity run (Ubuntu 24.04, GCC 13.3, glibc 2.39, as here) matched every array bit for bit except 142 coherence arrays, whose sampled values differ by at most 3.9·10⁻⁴ relative. The bit-for-bit reference therefore holds only on CPUs that compute RSQRTPS as this container's Intel Xeon does. Not changed: the math stays OSM's (docs/PLAN.md question 25). | `math/coherence.cpp`, `Coherence::calculate()` | CI `Parity, bit for bit` (`parity.py compare`) |

Also noticed, not tested:

* `OpenSoundMeter.pro` (tests-ci; v2 builds with CMake): the Qt version guard `!isEqual(QT_MAJOR_VERSION, 5):lessThan(QT_MINOR_VERSION, 15)` is inverted. It errors on Qt 6.0–6.14 and accepts Qt 5.0–5.14.
* `windowfunction.cpp:94` returns without a value on one path (GCC: `-Wreturn-type`).
* The Exponential window's comment says −140 dB; its edge value is −60.8 dB.
* `Measurement::clone()` (OSM's "clone" button) does not copy the offset or the input filter, so the copy measures with offset 0 dB and no input filter.
* `Measurement::setActive()` holds the data mutex while it closes the audio stream, and `writeData()`, which the backends call from their audio threads, takes the same mutex. A backend whose close waits for its audio thread would deadlock whenever that thread is already waiting in `writeData()`. The backends do not wait (ALSA sleeps 30 ms; the simulated interface waits at most 50 ms, then lets the write finish).
* The transfer-function magnitude is the average of each frame's |data| / |reference|, not a cross-spectrum estimate, so noise raises it: by 0.12 dB at 22 dB SNR, 0.02 dB at 30 dB and 0.003 dB at 40 dB (complex Gaussian noise and reference, by simulation), and a frame in which the reference nearly vanishes in one bin can raise that bin by 1 dB (`tst_simulated::transferFunctionIsTheMicsResponse`). This is how OSM measures, not a slip, so it is not listed as a finding.
* K weighting is not implemented: `Weighting::operator()` passes K through unchanged, and K is hidden in the UI (`tst_weighting::kIsNotImplemented` skips).

### Platform notes

* PinkNoise's LCG works on `unsigned long`, which is 32-bit on Windows and
  64-bit elsewhere, so the pink sequence differs by platform. Both are
  statistically fine, and the pink-noise tests are statistical.
* On ARM (Apple Silicon) the SIMD code uses NEON reciprocal square-root
  estimates. `tst_coherence` derives its tolerance from the estimate's
  precision on each platform.
* `SinBurst::sample()` (`generator/sinburst.cpp:52`) calls unqualified
  `sin()` on a float. With libstdc++ that is the C `double sin(double)`, so
  the envelope is computed in double and narrowed in the braced initialiser
  (GCC warns, `-Wnarrowing`; Clang on Linux rejects it, so CI's Linux job
  uses GCC). libc++ (macOS) has a float overload in the global namespace, so
  there the envelope is computed in float. The burst's samples therefore
  differ slightly between macOS and Linux. No test covers SinBurst yet
  (`tst_generators` covers white, pink, sine and sweep).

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
# Address + undefined behaviour sanitizers: the suite and the offline runner
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DAPP_SANITIZE="address;undefined" -DCMAKE_PREFIX_PATH=...
cmake --build build-asan
export ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
ctest --test-dir build-asan --output-on-failure
build-asan/tools/offline-runner/offline-runner --cases tools/offline-runner/cases.json \
    --signals /tmp/signals --out /tmp/asan.json        # signals: tools/offline-runner/README.md
python3 tools/offline-runner/parity.py compare tools/offline-runner/reference/qt5-linux-gcc13.json /tmp/asan.json
# optionally add -DCMAKE_CXX_FLAGS=-D_GLIBCXX_SANITIZE_VECTOR to the first call:
# ASan then also checks std::vector accesses past size() (clean since the U4 fix)

# Thread sanitizer (generator and audio-client threading)
cmake -S . -B build-tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DAPP_SANITIZE=thread -DCMAKE_PREFIX_PATH=...
cmake --build build-tsan --target tst_generators tst_threads tst_context
QT_NO_GLIB=1 TSAN_OPTIONS=ignore_noninstrumented_modules=1 build-tsan/tests/tst_threads
```

UBSan reports are fatal (`-fno-sanitize-recover=undefined`).

The ASan build is RelWithDebInfo, not Debug. `cmake/CompilerSettings.cmake`
gives RelWithDebInfo the release flags plus `-g`, and Qt6::Core defines
`QT_NO_DEBUG` for it, so:

* the offline runner's results stay bit-identical to the reference under the
  sanitizers, which shows that the sanitized build computes what the release
  build computes;
* `Q_ASSERT` is off as in release. In a Debug build the runner aborts: it reads
  the levels of every `Weighting` curve, K included, and `Measurement::level()`
  and `peak()` assert for K because `Weighting::allCurves` leaves it out (its
  meters are never created; release returns 0).

LeakSanitizer runs too. The runner's fake audio client deletes each stream
when it closes, as the real plugins do.

ASan has one suppression, in `asan.supp`: `strndup` called from inside
libxkbcommon-x11, which Qt's xcb platform uses when `tst_chartrender` opens
its window. That library passes a length that runs past its X11 reply buffer,
and with `strict_string_checks=1` ASan counts every byte of it as read.
`interceptor_via_lib` matches only calls made from inside that library.

Qt from the online installer is not built with TSan, so TSan cannot see the
synchronisation inside libQt6Core (QMutex and QSemaphore use futexes and Qt's
own atomics). Without help, every queued call is reported as a race.
The tests handle this without a suppression file:

* `common/threadutil.h`: `osmtest::post()` and `runIn()` queue a functor as
  `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` does, and add a
  `std::mutex` hand-off that TSan can see. This models only the ordering
  Qt's queue already guarantees; races between a setter and other threads
  are still reported. New tests that cross threads use them too, instead of
  `invokeMethod` (`tst_context` does).
* `QT_NO_GLIB=1`: Qt's own event dispatcher instead of glib's (glib is not
  instrumented either).
* `TSAN_OPTIONS=ignore_noninstrumented_modules=1`: ignore `memcpy` and
  `eventfd` interceptors called from inside libQt6Core.

There is intentionally no `tsan.supp`. TSan matches a suppression against
every frame of both stacks, and every setter runs under Qt's event loop, so
an entry such as `race:libQt6Core` would also hide the real races (U11).
What TSan reports with this setup is in OSM code. Before the U11 fix it was
12 reports in `tst_threads`, all of them U11 (`OutputDevice` gain,
`GeneratorThread` settings and polarity, the sine, sweep and noise parameters
read in `sample()`); since the fix it reports nothing in `tst_generators`,
`tst_threads` or `tst_context`. The CI TSan job is still allowed to fail;
make it required (remove `allow_failure` from its matrix entry) once it has
passed on CI.

`tst_simulated` under TSan reports U17 (5 reports, all in `Measurement`)
and nothing in the simulated interface. `tst_inputmonitor` reports U11
only (4 reports: `GeneratorThread::setChannels()` compares the channel set
outside its mutex, and the sine's sample rate and the stream's are written
by the generator thread while the output reads them) and nothing in
`InputMonitor` or the loopback; under ASan+UBSan it is clean. It is not in the CI TSan job until
U17 is fixed. Its two statistical checks skip there, because a Debug TSan
build cannot run four FFT-16384 measurements in real time (the test says
why when it skips); under ASan+UBSan they run. Some runs also report
`GeneratorThread`'s destructor against its `init()`: `Generator::~Generator()`
waits for the thread with `QThread::wait()`, whose synchronisation TSan
cannot see, so that one is a false positive of this setup.

The chart gallery's benchmark (`chart-gallery --benchmark`, four live
measurements drawn on the render thread) is also run under both, by hand,
under `xvfb-run`: under ASan+UBSan it is clean (LeakSanitizer found the
streams it once closed after `exec()` returned, ARCHITECTURE.md §8); under
TSan (with `QT_NO_GLIB=1`) it reports only U17 (3 reports: `m_error`
twice and `m_audioStream`), nothing in `app/charts`.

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
  On `v2`, `tools/offline-runner` does this for the parity check, without
  engine changes: it links a stand-in `audio::Client` and parks the timer
  thread. On `tests-ci` it was not possible without `src/` changes: `Measurement`'s constructor uses
  application singletons and starts a timer thread, its input goes through
  a private `m_audioStream`, and `audio::Client` creates the platform
  plugins itself. Two small changes would make it possible: a file or null
  audio plugin that `audio::Client` can be given, and a `Measurement`
  constructor without the timer (or a `calculate()` callable from the test),
  fed from `WavFile`. This would also cover the `measurement.cpp` site of
  #138.
* The audio plugins themselves (ALSA, CoreAudio, WASAPI) beyond
  `tst_threads::outputDeviceWhileChangingSettings`, which needs a device.
