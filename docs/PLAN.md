# Plan

How RigTune gets built, phase by phase. Each phase ends with a stop: I report what was done and measured, and wait for your review before starting the next phase.

* Scope comes from `docs/PARITY.md`.
* Structure from `docs/ARCHITECTURE.md`.
* Screens from `docs/DESIGN.md`.
* The rules are in `CLAUDE.md`.

## Status

| Phase | Content | State |
|---|---|---|
| 0 | Read the code; write ARCHITECTURE, PARITY, DESIGN, PLAN and CLAUDE.md | Done, approved |
| 1 | Engine on Qt 6 with CMake; every tests-ci test passing with the same tolerances; Qt 5 vs Qt 6 results compared | **Done, approved.** Engine in `engine/`, built with CMake and Qt 6.12; tests 447 pass, 0 XFAIL, 2 skips since `fixes` was merged (447/33/2 before); offline runner bit-identical to the Qt 5 build of the same sources before and after the merge; `.osm` fixtures from OSM 1.5.2; warnings baseline, dependency check, CI for three platforms (written, not yet run: nothing is pushed). |
| 2 | Chart components and a test page | **Done.** You started Phase 3 without answering open questions 14–18, so each one's "Until answered" applies. Charts in `app/charts` and `app/ui/charts`, `chart-gallery` with every plot type and a live stress page, `tst_timecurves`, `tst_chartgeometry`, `tst_chartrender`; tests 576 pass, 6 XFAIL, 2 skips. The stress targets are met here only with llvmpipe limited to 2 threads (§2.4). CI written, not run (nothing is pushed). Open questions 14–18. |
| 3 | App shell, Setup assistant, main workspace | **Done.** You started Phase 4 after answering open question 19. The app (`app/`): menus, toolbar, Traces panel, plot stack with the five layouts, Inspector, status bar, banners and empty states; the Setup assistant with both paths; the command palette and shortcut sheet from one command table; save and open in the new format, autosave and recovery; Preferences and About. Tests 650 pass, 6 XFAIL, 3 skips, with a Qt Quick Test of Setup (both paths, every level row, the delay within one sample, keyboard only). Setup is ready 0.4–0.55 s after start here; the app's `--benchmark` meets the §2.4 targets with llvmpipe at its default and at 2 threads (§3.5). CI written, not run (nothing is pushed). Open question 19 answered after the review: Play resets the averages after its fade-in (D63). |
| 4 | Compare, SPL, presets, `.osm` open, undo/redo, accessibility | **Done, waiting for review.** Undo/redo, Compare, opening and exporting OSM 1.5 files, the SPL panel and Calibrate SPL, presets, import and export, the accessibility pass, Phase 3's gaps, and the parity review with every v1 row checked (PARITY.md §9); the old `qml/` and `src/` deleted. Tests 926 pass, 7 XFAIL, 3 skips; offline runner bit-identical. Open questions 20–23 answered: fixes 21 and 22 applied, U20 left for v1.1 (§4.4) |
| 5 | Packaging in CI (dmg, Inno Setup + zip, AppImage) | **Done, waiting for review.** The name RigTune (D77) and the fork's identifier `io.github.seth-gantz.RigTune` (question 10), the icon (D78), About with the notices (D79), Setup's Driver choice with the ASIO logo (D80); `packaging/` with the three package scripts, the pinned tools and the branding check (D81, D82); `.github/workflows/release.yml`; the README for RigTune. Tests 930 pass, 7 XFAIL, 3 skips. CI built all three packages (release run 51244077519); each passed the tests and the branding check, and started on a fresh runner: the Windows installer and zip on Windows Server 2025, the AppImage on Ubuntu 22.04 and 24.04, the disk image on macOS 15 on Intel and on Apple silicon. Fixes found there: Setup's test signal starts on the same interface (D84), and the AppImage's system libraries are listed in `packaging/README.md`. Questions 3 and 24 answered: the old website is gone from `docs/`. |

## Branches and commits

* Work happens on `v2`, which starts at `tests-ci` (8091474), so the test suite and CI come along. Nothing is pushed. You push, or I ask first.
* The 14 approved fixes are on the local branch `fixes` (tests-ci + 15 commits). They were merged into `v2` after the Phase 1 parity comparison (open question 1), and the parity reference moved to the Qt 5 build of `fixes` (§1.2 step 6).
* One commit per logical step, each building and passing the tests. Commit messages explain why, and end with the session trailers.
* Files moved from `src/` keep their history (`git mv` in a commit of its own, before any edit) and their copyright headers.
* New files carry `SPDX-License-Identifier: GPL-3.0-or-later`. OSM's headers say "version 3 … or (at your option) any later version".

---

## Open questions

These need your answer. Each says what happens until it is answered.

| # | Question | Recommendation | Until answered |
|---|---|---|---|
| 1 | ~~When should the `fixes` branch (14 approved fixes) be merged into `v2`?~~ **Answered: after the comparison.** | **After** the Phase 1 parity check. The Qt 5 reference build is `tests-ci`, so comparing unfixed with unfixed shows that the port alone changes nothing. Then merge `fixes`, and the expected failures turn into passes exactly as they did on `fixes`. | Phase 1 runs against tests-ci behaviour: 418 pass, 33 expected failures, 2 skips. |
| 2 | ~~The app's name.~~ **Answered: RigTune. What follows from it is DESIGN.md D77; the reverse-DNS identifier waits for question 10.** The app's name. It also sets the bundle ID, the settings location, the session file extension and the installer names. | — | `RigTune` in docs and strings; the CMake variable `APP_NAME` and `APP_ID` default to `app`. It blocks Phase 5. |
| 3 | ~~What to do with the website in `docs/`?~~ **Answered (with question 24): delete it on `v2`; done in Phase 5. Git history keeps it.** `docs/` also holds the Open Sound Meter website (Jekyll, with a `CNAME` for opensoundmeter.com). Move it, delete it on `v2`, or leave it? | Delete it on `v2`: it is OSM's branding and is served from upstream. Git history keeps it. | Left alone; the new docs sit next to it. |
| 4 | ~~Qt 6.12 in this container~~ **Answered: allowed; Qt 6.12.1 is installed with aqtinstall.** Qt 6.12 in this container: `download.qt.io` and its mirrors are blocked by the network policy, and Ubuntu's apt has only Qt 6.4.2. | Allow `download.qt.io` (and one mirror) for this environment, so `aqtinstall` from PyPI can fetch Qt 6.12. I will ask through the environment's approval prompt at the start of Phase 1. The alternative is building Qt 6 only in CI, which makes every iteration a CI round trip. | Phase 1 cannot build anything with Qt 6 locally. |
| 5 | Music-Noise: the licence of `audio/Music-Noise_*.wav` is not stated. Ask the upstream author, or leave it out? | Leave it out of v1 unless you get a written yes. | Not offered. |
| 6 | ~~How should CI get the ASIO SDK?~~ **Answered: (a), committed in `third_party/asiosdk/`.** *Download approved and done: SDK 2.3.5, findings in ARCHITECTURE.md §8.* (a) Commit only the ten files the build compiles, plus `LICENSE.txt` and the logo artwork, under `third_party/asiosdk/`. The GPLv3 option and the BSD-style licence of the `host/` files both allow this. (b) Have CI download the zip from steinberg.net and check its SHA-256. | (a). The GPL source of a Windows release must include the SDK files compiled into it anyway, so committing them keeps the source complete. CI then does not depend on a dated download URL that Steinberg replaces with each release. | The Windows build has no ASIO; WASAPI only. |
| 7 | The performance bar names "a 2020-era laptop". Which machine should the numbers come from? | Your laptop. I add a `--benchmark` mode that runs the 4 × TF scenario with a simulated interface and prints the numbers (Phase 2 for charts, Phase 3 for the full app). CI runners give comparable numbers between runs, but they are not laptops. | I report CI-runner numbers and label them as such. |
| 8 | Icon set: Lucide (ISC)? | Yes (DESIGN.md D12). | Lucide. |
| 9 | Linux packaging: linuxdeploy + linuxdeploy-plugin-qt + appimagetool, each pinned to a release and a SHA-256? | Yes. | Planned that way. |
| 10 | ~~The fork's public URL?~~ **Answered: https://github.com/seth-gantz/Rigtune. About ▸ Source code opens it; the reverse-DNS identifier is `io.github.seth-gantz.RigTune` (DESIGN.md D77).** The fork's public URL, for About ▸ Source code (the GPL source offer) and for the CI badge. | — | — |
| 11 | Copyright line for new files ("Copyright (C) 2026 *name*"). | Your name or "RigTune contributors". | "RigTune contributors". |
| 12 | ~~Approve fix 15: initialise `Measurement::m_resetDelay`?~~ **Answered: approved; applied as U12 (tests/README.md).** Approve fix 15: initialise `Measurement::m_resetDelay` to `false` in the constructor? It is read on the first `transform()` before anything sets it, which UBSan reports when a Measurement is opened from a file (tests/README.md). | Approve. `false` is what the runner's zeroed memory gives, so every result stays bit-identical; a test opens a session under UBSan. | CI runs the fixture check under UBSan as allowed to fail. |
| 13 | ~~Approve fix 16: initialise `Windowing::m_usedMode` and `m_resize`?~~ **Answered: approved; applied as U13 (tests/README.md), and the UBSan fixture check in CI is required.** Approve fix 16: initialise `Windowing::m_usedMode` to `Mode::FFT10` and `m_resize` to `true` in the constructor? `resizeData()` reads `m_usedMode` on the first `update()` before anything sets it; UBSan reports it once U12 no longer stops the run first (tests/README.md). | Approve. With `m_resize` true the first update sets everything up, as it does today because `timeDomainSize()` is still 0; no result changes. Then the UBSan fixture check in CI becomes required. | CI runs the fixture check under UBSan as allowed to fail. |
| 14 | Approve fixes 17 and 18, for the group-delay plot (tests/README.md U14, U15)? **17:** each band divides the change of the band means of the unwrapped phase by the change of the bands' mean bin frequencies, not their last-bin frequencies. **18:** the first band, which has no band below it, takes the second band's value instead of its phase over its frequency. | Approve both. Today a pure 1 ms delay reads 0.897 ms at 1/3 octave in wide bands and 0.75–1.5 ms where bands are one or two bins wide; an inverted polarity bends the curve's low end. With both fixes every band of a pure delay reads the delay within 0.01 ms. The SPL readings, the other plots and the offline-runner results do not change (group delay is computed only for the plot). | The plot keeps OSM's expressions; the tests mark U14 and U15 as expected failures. |
| 15 | Approve fix 19, for the LPF averaging (tests/README.md U16)? Compute the 1/4 Hz Bessel filter's gain constant from its float coefficients, so that it passes a steady value unchanged. Today it passes 1.0017 (+0.015 dB). | Approve. Every LPF-averaged magnitude, RTA/spectrum level and impulse response then reads 0.015 dB lower, which is correct; the parity reference changes for the cases that use LPF averaging, and the new reference is recorded as for the other fixes. The 1/2 Hz and 1 Hz filters are already within 0.001 dB. | The averaging keeps OSM's filter; the test marks U16 as an expected failure. |
| 16 | Approve fix 20, for Measurement's threading (tests/README.md U17)? Make `m_error` and the input channel numbers atomic, and read `m_audioStream` in `writeData()` only under the data mutex. | Approve. Threading only: no result changes (the offline runner stays bit-identical), and the app will change channels while measuring. Then `tst_simulated` joins the CI TSan job. | The engine keeps OSM's code; TSan reports it on `tst_simulated`, which CI's TSan job does not run. |
| 17 | Keep the charts' coherence fade on each band's own coherence (tests/README.md U18)? OSM's renderers carried a running coherence into bands 1–3, so the fade of the first four spline segments differed: up to 26 Hz at 1/12 octave, 42 Hz at 1/3 (FFT 16384, 48 kHz). | Keep. It changes only how faded the lowest segments look, not any value; matching OSM would mean copying an accumulator slip into new code. `tst_chartgeometry` shows the difference and that everything else is OSM's exactly. | The charts use each band's coherence. |
| 18 | The Linux CI runners have no GPU, so Mesa's llvmpipe rasterises on the CPU, with one thread per core by default; those threads compete with the four measurements, and about 1 % of frames then take 45–75 ms (§2.4). With `LP_NUM_THREADS=2` the same run meets every target. May the Linux CI benchmark set `LP_NUM_THREADS=2`? | Yes, labelled: the benchmark prints the adapter and the setting, and the report gives both runs. A laptop with a GPU does not rasterise on its cores; the setting approximates that, and does not change what the app does. The macOS runner renders with Metal. The Windows runner renders with WARP, Direct3D's software rasteriser, which may contend the same way; I know of no documented setting for its threads, so until its numbers are in, CI reports them without gating on them. | CI runs the benchmark with `LP_NUM_THREADS=2` on Linux and reports both. The target itself is not changed. |
| 19 | ~~Should Play restart the averages after its fade-in?~~ **Answered: yes; done as DESIGN.md D63, tested by `tst_viewmodels`.** Should Play in the workspace restart the averages of the live measurements once its fade-in has finished, as Setup now does (D58)? OSM keeps them, so the seconds without a signal before Play and the fade-in stay in the low-pass average for tens of seconds: in the Setup Quick Test they read +4.7 dB at 3.6 kHz for a mic at 0 dB. | Yes, for measurements whose reference is the test signal (the loopback or the internal reference), and only when Play starts from silence. It does what R does by hand at the right moment; no averaging math changes. | Play keeps the averages; press R (Reset averages) once the fade-in ends. |
| 20 | ~~Approve fix 21, for the phase of Union's Subtract and Diff?~~ **Answered: approved; applied (tests/README.md U19), and Compare shows the phase difference (DESIGN.md D76). It changed no offline-runner array: the runner's only union is in the fixture session, which saves its settings, not its data (tools/offline-runner/README.md).** Approve fix 21, for the phase of Union's Subtract and Diff (tests/README.md U19)? Take the phase of A relative to B from A · conj(B), normalised, instead of the sign of sin A − sin B. | Approve. Today about half the bins read −x for x; with the fix every bin reads right within 2.5·10⁻⁷ rad (`tst_union`), and Compare's difference plot can show phase. Magnitudes do not change. The offline runner's Diff case's phase changes, and its new reference is recorded as for the other fixes. | Compare's difference shows magnitude only (D66); kept Difference traces and Subtract or Diff traces from files show the engine's phase, as OSM does; `tst_union` marks U19 as an expected failure. |
| 21 | ~~THD+N below 1 %: the engine's percent with two decimals?~~ **Answered: yes, as the SPL panel already writes it (DESIGN.md D68).** THD+N below 1 % (tests/README.md U21): write it as the engine's percent with two decimals ("0.50 %")? OSM wrote the percent times 1000 with "‰", 100 times the value. | Yes. It is the value the engine computes, in the unit of the readings above 1 %. | The SPL panel writes percent, two decimals below 1 % (D68). |
| 22 | ~~Approve fix 22, for impulse text import?~~ **Answered: approved; applied (tests/README.md U22).** Approve fix 22, for impulse text import (tests/README.md U22)? Skip lines whose first two fields are not numbers, as the transfer-function import already does. | Approve. A header line then no longer adds a sample of 0 at 0 ms; files without a header read as today. No measurement result changes, only what a text file imports as. | The import keeps OSM's rule; `tst_import` marks U22 as an expected failure. |
| 23 | ~~Fix U20 now?~~ **Answered: no; left for the v1.1 file work. `tst_osmfiles` keeps U20 as an expected failure.** Fix U20 now (tests/README.md)? A snapshot keeps each phase as a float unit vector and saves its angle, so opening and saving it again moves some phases by an ulp or two, and they do not settle: 23 of 264 in `stored.osm`, the same 23 OSM 1.5.2 moves. Fix 23 would keep the angle as read and save it while the data is unchanged. | Not for v1. 2 ulps of π is 5·10⁻⁷ rad, which no plot or readout shows; the cost is that two saves of the same file differ in a few digits. The fix touches how `Stored` keeps its data, which is better done with the v1.1 file work. | Saving keeps OSM's behaviour; `tst_osmfiles` marks U20 as an expected failure. |
| 24 | ~~Delete the website from `docs/`?~~ **Answered: yes (the same as question 3, which had gone unanswered); deleted.** `docs/` still holds the original project's website (Jekyll pages, its images and logo, and `CNAME` with its domain). Delete it from `v2`? | Yes. It is not in any package, but GitHub Pages on the fork would serve another project's site and claim its domain, and the README and the four planning documents are what `docs/` is for now. | Left as it is. Don't turn on GitHub Pages for `docs/` on the fork. |
| 25 | How should CI compare coherence with the reference (tests/README.md U23)? Coherence uses the SSE approximate reciprocal square root, whose bits differ between Intel and AMD processors, so the bit-for-bit parity check passes on runners whose CPU computes it as this container's Intel Xeon does and fails on the others (142 coherence arrays, at most 3.9·10⁻⁴ relative; everything else identical). GitHub assigns Linux runners of both kinds, so the check fails at random. | Keep every other quantity bit for bit, and compare coherence within 3 × 2⁻¹² relative: two RSQRTPS approximations at Intel's documented bound of 1.5 × 2⁻¹² each, plus a few float roundings: a limit of 8·10⁻⁴. Changing the math to an exact square root would change every coherence value and needs your approval under rule 1; the tolerance changes only what CI accepts. | The check stays bit for bit and fails on runners whose CPU differs. Read a failure that lists only coherence as this. |

---

## Phase 0: documentation (done)

Delivered:
* `docs/ARCHITECTURE.md`: layers, what goes into the engine, the 27 places engine and interface are tangled today, the engine API sketch, chart design, session files, build, audio backends, branding and licence.
* `docs/PARITY.md`: every OSM 1.5.2 interface feature marked v1, v1.1 or dropped, with reasons.
* `docs/DESIGN.md`: wireframes and rules for every v1 screen, with 20 recorded decisions.
* This plan, and `CLAUDE.md`.

---

## Phase 1: engine on Qt 6 with CMake

**Goal:** the measurement engine builds as a library on Qt 6.12 with CMake, with no Qt Quick or QML dependency. Every tests-ci test passes with the same tolerances, and recorded signals give the same results through the old Qt 5 code and the new engine.

### 1.1 Toolchain

* **Locally:** Qt 6.12 through `aqtinstall` (needs open question 4), CMake ≥ 3.24 and Ninja from PyPI or apt, GCC 13.
* **CI:** `jurplel/install-qt-action`, pinned to a commit SHA like the existing actions, with Qt 6.12 on all three platforms. Check that it supports 6.12 and read Qt 6.12's list of supported platforms and compilers. That list sets the minimum macOS, Windows and Linux versions we can claim, and whether C++20 is usable (ARCHITECTURE.md §7).

### 1.2 Capture the Qt 5 reference first

This happens before any engine code changes, so the reference is the code as it is on `tests-ci`. *Done for steps 1–4 and 6; step 5 follows with the port.*

1. **The offline runner (`tools/offline-runner`, README there).** A command-line program that reads two-channel float WAVs (mic, reference) and a JSON list of cases. It feeds the samples through a real `Measurement` and writes, at chosen ticks:
   * the frequency data: frequency, module, magnitude, magnitudeRaw, phase (re, im), coherence, peakSquared, crestFactor (crest factor is where meanSquared shows; it has no accessor of its own);
   * the impulse response (time, value);
   * the estimated delay and its delta;
   * the level meters: level and peak for each weighting (A, B, C, K, Z) and time (Fast, Slow), the reference level, and both peak readouts.

   Leq and THD+N are not computed by `Measurement` but by the meter chart (`src/chart/meterplot.cpp`, `levelplot.cpp`); their math is covered by `tst_meter`, and they get runner coverage when they move into the engine (T20).
2. **Determinism without changing `src/`.** *Changed from the plan:* no seam patch was needed, so there is nothing to approve here. Today a Measurement pulls audio from `audio::Client` and computes on its own 80 ms timer thread. The runner:
   * links its own `audio::Client` (`fakeclient.cpp`) in place of `src/audio/client.cpp` and the platform plugins. It reports one input device with the signal's sample rate; `openInput()` returns a stream that never delivers audio;
   * parks the timer thread: a direct connection to `readyRead` blocks that thread inside the first `transform()` it completes (on zeros, before any audio) until the case ends. From then on the runner calls `writeData()` with exactly 80 ms of samples and then `transform()`, as the timer would;
   * delivers the queued `onSampleRateChanged()` and calls it once more, so the start state does not depend on thread timing, and allocates the Measurement over zeroed memory, so the member its constructor leaves uninitialised (`m_resetDelay`, until U12 initialised it) starts the same in every run;
   * runs every case twice in fresh objects and fails if the two runs differ in any bit.

   The seam in the API (T6, T23, T24) still comes with the port; the runner does not depend on it. The same `main.cpp` builds against the Qt 5 sources (`tools/offline-runner/qt5/offline-runner.pro`, pointed at a temporary worktree of `tests-ci`; it also builds v2's layout) and against the Qt 6 engine.
3. **Signals.** `tools/offline-runner/make_signals.py` (numpy 2.5.5 and scipy 1.18.1, the versions `tests/reference/generate.py` used; fixed seeds) writes:
   * pink noise through a modelled loudspeaker and room (3 ms, high-pass, +6 dB peak, a reflection, noise 40 dB down) at 44.1, 48 and 96 kHz;
   * an exponential sweep, inverted, 10 ms late and low-passed;
   * a 1 kHz tone (levels, peaks, the notch filter);
   * noise with a silent reference (the transfer function divides by zero);
   * pink noise 80 ms late (the delay finder; longer than the small FFT windows);
   * a microphone calibration file.

   *Changed from the plan:* no clipping signal (the engine does not detect clipping; the tests cover peak meters) and one noise level instead of three (the coherence and averaging paths do not branch on the signal-to-noise ratio). The WAVs are generated, not committed; their SHA-256 values are in the reference, and the comparison checks them first.
4. **Settings matrix** (`tools/offline-runner/cases.json`, 50 cases, one factor at a time around the defaults FFT 2¹⁴, Hann, low-pass averaging at 0.25 Hz): every FFT size 2¹⁰–2¹⁶ and LTW; every window; averaging off, low-pass at 0.25, 0.5 and 1 Hz, FIFO 1, 8 and 64; delay both ways and polarity; each input filter; a calibration file; the loop reference; gain and offset; swapped channels; and the other sample rates and signals with a few settings each. Each case runs 60 ticks (4.8 s) and is captured after tick 1, tick 24 (the first delay-finder run) and tick 60.
5. **Saved files.** The Qt 5 build also saves `.osm` fixtures holding every item type (Measurement, Stored, Union, StandardLine, Filter, Windowing, Group, Equalizer), for the Phase 4 loader tests (ARCHITECTURE.md §6). *Done: `tests/fixtures/osm-1.5.2/` (session, one snapshot, one equaliser; 1.3 MB). OSM 1.5.2 does not round-trip them exactly (23 phase values move by one float ulp); `roundtrip.json` records how, and `offline-runner --check-fixtures` requires the Qt 6 engine to do exactly the same, which it does.*
6. **The reference is committed** as `tools/offline-runner/reference/qt5-linux-gcc13.json` (480 KB). *Changed from the plan:* the full outputs are 69 MB, so the file holds, per case and capture, the SHA-256 of every array plus 16 sampled values of each (for the tolerance comparison on other platforms), and the signals' hashes. It was produced with Qt 5.15.13 and GCC 13.3 on Linux x86-64 at the qmake release flags (`-O2 -fno-fast-math -std=gnu++1z`). *Since `fixes` was merged, the reference is the same build of `fixes` instead of `tests-ci`; the Qt 6 engine is bit-identical to each in turn, and the runner's README lists what each fix changed.* `parity.py compare` checks a run against it bit for bit; `parity.py diff` compares two full dumps array by array. As a check that the comparison is sensitive, the same Qt 5 code built with `-mfma -ffp-contract=fast` differs in 1390 of the 1800 arrays (the delay estimates stay the same).

### 1.3 Restructure and port

*Progress: all steps done. Step 3: every listed tangle except T3, which moves to Phase 3 (DESIGN D26). Step 8: `engine/CMakeLists.txt` and `cmake/check_engine_sources.sh` (ARCHITECTURE.md §7). The Qt 6 API changes so far: `QList` iterators are no longer pointers (`group.cpp`); a pointer property needs its complete type in moc (`Q_MOC_INCLUDE`, `sourcelist_shared.h`); `QMetaProperty::type()` and `QByteArray::count()` are deprecated (`remote/`, `wavfile.cpp`); `QByteArray::data_ptr()` changed and `QUuid`'s string constructor is explicit (`remote/`). Qt 6 moc stores `REVISION 1` as `0xFF01`, which would have published the properties marked `NO_API_REVISION` (`remote::isApiProperty()`, tested by `tst_remoteapi`). CMake's AUTOMOC compiles all moc files in one unit, so a stale forward declaration in `server.h` broke `moc_group.cpp`; it is removed. The calibration loader's `QTextStream` now reads UTF-8 on every platform instead of the locale's encoding; calibration files are ASCII numbers, so nothing changes.*

1. Add the CMake skeleton (ARCHITECTURE.md §7): `engine` as a static library, the tests via CTest, and `offline-runner`. The CMake build uses the same optimisation flags as qmake (`-O2`, no fast-math, the same floating-point contraction setting), so results can be compared exactly. It also keeps qmake's defines where the engine depends on them: `WIN64` on x64 MSVC (the #138 NaN checks) and `NDEBUG` in MSVC release builds.
2. `git mv` the engine sources from `src/` into `engine/` (ARCHITECTURE.md §2), in a commit of their own.
3. Untangle, one commit each: T2, T3 (engine side), T6, T7, T15, T19, T20 (engine side), T21–T24 and T26 (ARCHITECTURE.md §3).
4. Port Qt 5 APIs that Qt 6 removed. Examples: the `QVariant::Type` switch in the remote server becomes `QMetaType::Type`, and `QRegExp` becomes `QRegularExpression`. The full list is recorded as it is found. Each change is mechanical, with no math involved.
5. Port the 12 test executables from qmake to CMake without touching test code, tolerances or reference data. Only the build files change. *Each test now links the engine library instead of compiling a hand-picked file list; same objects, same flags.*
6. Add the remote-API snapshot test (T15): it lists the published properties per class and compares with a committed file.
7. Build the ASIO plugin on Windows from `third_party/asiosdk/` (SDK root on the include path, ARCHITECTURE.md §8). CI checks `sha256sum -c third_party/asiosdk/SHA256SUMS`, so the files stay unchanged.
8. Add a dependency check: the `engine` target must link only Qt6::Core, Qt6::Gui and Qt6::Network, checked in CMake and in CI.
9. **Old code stays in the tree as reference:** `qml/`, `src/chart/` and the remaining `src/` files the new app replaces. They are no longer built. They are deleted at the end of Phase 4, after the parity review. *Done (ARCHITECTURE.md §2).*

### 1.4 Warnings baseline

*Done: `cmake/warnings-baseline.txt` holds the GCC 13 warnings, 18 in 8 files, and `cmake/check_warnings.py` checks a build log against it. Changed from the plan: no code builds with `-Werror` (DESIGN D29). New code includes inherited headers, and their baseline warnings would fail it: the offline runner did, on `fouriertransform.h:135`. Instead, a file that is not in the baseline may have no warnings, and the check enforces that for every compiler that has a section; that covers `app/`, the runner, the tests and new files in `engine/` alike. The `[clang]` and `[msvc]` sections come from their first CI run, which prints them; until then those jobs report the warnings without failing.*

* Record the warnings that inherited code produces today under `-Wall -Wextra` (GCC/Clang) and `/W4` (MSVC), per file, in `cmake/warnings-baseline.txt`.
* New code (`app/`, and new files in `engine/`) builds with warnings as errors.
* For inherited files, a CI step compares the warning count per file with the baseline and fails if any count goes up.
* Fixing an inherited warning lowers the baseline in the same commit. A fix that touches math needs a test and your approval, like any math change.

### 1.5 CI

*Done in `.github/workflows/ci.yml`: Linux (GCC 13), macOS (Apple clang, arm64) and Windows (MSVC x64) build with Qt 6.12.1 from install-qt-action, check warnings against the baseline, run CTest and print the Qt Test totals, and run the offline runner (bit for bit on Linux, `parity.py report` elsewhere, DESIGN D28). The signals are generated once, on Linux, and shared as an artifact. Linux also runs ASan+UBSan (the tests and the runner, RelWithDebInfo) and TSan (allowed to fail until it has passed on CI; it reports nothing locally since `fixes` was merged). Windows verifies the ASIO SDK checksums and that the WIN64 code paths are built. Not run yet: nothing is pushed, so the macOS and Windows builds and the `[clang]` and `[msvc]` baselines wait for the first run.*

* New jobs: CMake + Qt 6.12 on Linux, macOS and Windows; ASan+UBSan and TSan on Linux; the parity comparison.
* The qmake/Qt 5 jobs are removed when the qmake project is.
* The TSan job stays "allowed to fail" until `fixes` is merged, because the known generator races (U11) are only fixed there. *Merged; it stays allowed to fail until it has passed once on CI.*
* All actions are pinned to commit SHAs. `actionlint` stays clean.

### 1.6 Acceptance

* `ctest` passes locally on Linux and in CI on all three platforms, with exactly the tests-ci counts: **418 pass, 33 expected failures, 2 skips**, plus the 29 passes of the new `tst_remoteapi`, `tst_levels` and `tst_context` (447 in all). After `fixes` is merged: 447 pass, 0 expected failures, 2 skips.
* **Parity on Linux x86-64 with GCC 13:** the Qt 6 engine's output is **bit-identical** to the Qt 5 reference for every recording and every setting. *Met before and after the merge of `fixes`, each time against the Qt 5 build of the same sources.*
* **Parity on macOS and Windows** (different compilers, and arm64 on Apple Silicon, where the compiler may fuse multiply-adds): differences are reported per quantity. They must be within the tolerances already justified in the tests-ci suite for the same quantity. Any difference outside them is investigated and explained before acceptance, and no tolerance is loosened to pass.
* The engine has no Qt Quick or QML dependency (the check from 1.3 step 8).
* The Windows build includes ASIO, and the SDK files' checksums verify.
* No new warnings against the baseline. ASan+UBSan are clean. *Met for the tests and the runner's cases (also with `_GLIBCXX_SANITIZE_VECTOR`); opening and writing a saved session is clean since U12 and U13, and CI checks the opening.*
* **Report:** what moved, every non-mechanical change with its reason, parity results, and test counts.

---

## Phase 2: charts and a test page

**Goal:** the scene-graph chart components from ARCHITECTURE.md §5, proven fast enough before any screen is built on them.

### 2.1 Components (`app/charts/`)

*Changed from the plan:* one item per plot family instead of one per element (DESIGN.md D38): `FrequencyPlot` (magnitude, phase, coherence, group delay, RTA line and bars), `TimePlot` (impulse, step response, level over time), `Spectrogram` with `ColorBar`, and `Grid`; the crosshair is QML (D34). ARCHITECTURE.md §5 describes what was built. The impulse and step curves moved to `engine/analysis/timecurves` with OSM's expressions, like the band values (T19).

* `FrequencyAxis`: the shared log axis, zoom state and the crosshair frequency.
* `TraceLineItem`: one trace as a CPU-built triangle strip, 1–3 px, with optional per-vertex alpha for the coherence fade and split at phase wraps.
* `BarsItem` for RTA bars, `GridItem`, axis labels in QML, `CrosshairItem`, and a values-table model.
* `SpectrogramItem`: a texture ring buffer with the inferno colour map (DESIGN.md §9.5).
* Band reduction comes from `engine/analysis/bandLevels()` (T19).

### 2.2 Test page

* `chart-gallery` is a small executable, not shipped. Its pages show every plot type with synthetic data, both themes and three scales.
* A stress page runs **4 transfer-function measurements at 48 kHz with FFT 16384** through the real engine, fed by the simulated interface.
* The **simulated interface** is an `audio::Plugin` that produces a reference signal and a "mic" signal through a known filter, delay and noise. It is used for tests, the gallery and `--benchmark`, and the app never offers it in its device list.

### 2.3 Tests

* Unit tests for geometry: band → vertices, triangle-strip widths, wrap splitting, axis mapping, buffer reuse (no allocations after warm-up, checked with a counting allocator in the test).
* A smoke render on each CI platform:
  * Linux: Mesa llvmpipe under `xvfb-run`;
  * macOS: Metal;
  * Windows: WARP Direct3D.
  * The test checks that the item renders without errors and draws pixels where expected.
* No golden-image comparisons: they are fragile across GPUs and drivers.

*Done:* `tst_chartgeometry` (39) and `tst_chartrender` (6). The smoke test checks positions and colours of a few pixels, not images. It found that a scene-graph node first rendered with no vertices stays undrawn (the level history drew nothing), now fixed and covered. Qt's offscreen platform has only the software backend, which draws no charts (DESIGN.md D40), so the smoke test needs a display: `xvfb-run` on Linux.

### 2.4 Measuring "does not freeze the interface"

The stress page records, for 60 s:

| Metric | How | Target |
|---|---|---|
| GUI-thread stall | A 1 ms `QTimer` probe on the GUI thread records the longest gap between ticks | Max ≤ 100 ms, 99th percentile ≤ 20 ms |
| Frame interval | `QQuickWindow::frameSwapped` timestamps | 99th percentile ≤ 33 ms (≥ 30 fps) at a 60 Hz display |
| Lock hold time on the render thread | Time inside each source's `Data` lock in `updatePaintNode` | Reported; above 2 ms prompts a design review (ARCHITECTURE.md notes on threading) |
| CPU use | Process CPU time over wall time | Reported |

* `--benchmark` prints these as one JSON line plus a readable table, with the platform, graphics API, MSAA and adapter (the GPU, or the software rasteriser standing in for one).
* The report gives the CI runners' numbers. Your laptop's numbers come once you run it (open question 7).
* *Found:* on a machine without a GPU, Mesa's llvmpipe rasterises with one thread per core, and on 4 cores those threads compete with the four measurements: about 1 % of frames take 45–75 ms although the render thread's own work stays under 15 ms per frame and the chart sync under 6 ms (Qt's `QSG_RENDER_TIMING`). Limited to 2 threads (`LP_NUM_THREADS=2`) the same run meets every target (open question 18).
* *Found (lock hold):* the 99th percentile is 0.3 ms in every run (60 s, 100 % and 200 % scale). The maximum is 0.6–0.9 ms with `LP_NUM_THREADS=2` and 2.2–2.8 ms with llvmpipe's default of one thread per core, where the process uses 165–250 % CPU on 4 cores: the long holds follow the oversubscription, so they are the thread being descheduled inside the lock rather than slow work there. Not a reason for double buffering now; the Phase 3 metrics re-measure it in the full app.

### 2.5 Acceptance

* Every plot type is on the test page on all three platforms.
* The stress targets are met on the CI runners.
* Tests and the warnings check pass.
* **Report:** screenshots of the gallery (dark and light themes, 100% and 200% scale) and the benchmark numbers.

---

## Phase 3: app shell, Setup assistant, main workspace

**Goal:** the app a user starts. DESIGN.md §2–§6, §9–§12, §15 (open and save in the new format) and §16 (About, Preferences).

### 3.1 Tasks

1. **App skeleton:**
   * `main.cpp` registers only view models and chart items (T1);
   * a QML module with ahead-of-time compilation;
   * Fusion style, the `Theme` singleton and Lucide icons;
   * settings through an app-side service (T11), window state (T12), the log folder;
   * the file dialog from `QtQuick.Dialogs` (T17).
2. **Audio additions (T25):** supported sample rates, setting the rate, and reporting the buffer size, on CoreAudio, WASAPI (report only), ALSA and ASIO (if built). Tested with the simulated interface. Real devices are checked by hand on your hardware.
3. **`InputMonitor`:** level meters for any channel without a Measurement, for Setup step ②.
4. **View models:**
   * `DeviceListViewModel`, `SetupViewModel` (with `SetupThresholds`);
   * `TracesViewModel` (selection, order, colours, quality badge), `TraceViewModel`, `MeasurementSettingsViewModel`, `SnapshotViewModel`;
   * `GeneratorViewModel` (with the stepped fade-in, D2), `LayoutViewModel`, `StatusViewModel`, `CommandRegistry`, `AppearanceViewModel`.
   * Each is a thin QObject over the engine, unit-tested without QML.
5. **Setup assistant**, all steps and both paths (DESIGN.md §6).
6. **Workspace:** toolbar, plot stack with the five layouts, Traces panel, Inspector, status bar, empty states, banners, tooltips, menus (DESIGN.md §4–§5).
7. **Command palette and shortcut sheet,** generated from `CommandRegistry` (§11, §12).
8. **Save and open the new session format,** and autosave with recovery prompt (T13). Opening `.osm` arrives in Phase 4.

### 3.2 Tests

* View-model tests (Qt Test).
* Qt Quick Test for the Setup flow with the simulated interface: both paths, the level-check messages for each threshold row, delay found within one sample of the simulated delay.
* A keyboard-only run through Setup and the main actions.

### 3.3 Measurements

* **Time to a ready Setup assistant:** `QElapsedTimer` from the start of `main()` to the first `frameSwapped` of the Setup sheet, with its device list populated or showing "Looking for audio interfaces…". Logged on every start, and in `--benchmark`.
  * Target: under 3 s cold on the CI runners. Your laptop's figure is reported separately.
* **The Phase 2 freeze metrics, re-run in the full app,** with the Transfer function layout, 4 measurements, the Traces panel and the Inspector open.

### 3.4 Acceptance

* Setup can be completed with the simulated interface in CI, and with a real interface on your machine (manual check).
* The workspace matches DESIGN.md.
* The performance targets are met.
* No new warnings. All tests pass on all three platforms.
* **Report:** screenshots, a short screen recording if possible, and the numbers.

### 3.5 Results

Measured in this container: 4 cores, no GPU, Xvfb with Mesa llvmpipe, 4× MSAA. CI runners report their own numbers once pushed; your laptop's come when you run `app --benchmark` (open question 7).

* **Time to a ready Setup assistant** (`--startup-time`, a first start with empty settings): 395–430 ms over five runs with a warm disk cache; 413, 547 and 521 ms at the start of the three benchmark runs. Target: under 3 s.
* **The freeze metrics in the app** (`app --benchmark`, 60 s after a 5 s warm-up): Setup closed, the Transfer function layout, the Traces panel and the Inspector open, the first trace selected, four transfer functions from the simulated interface (FFT 16384, 48 kHz, Long averaging), pink noise playing through the loopback. The app asks for a frame after every frame, so every frame has work, as the stress page's animation gives it.

| Metric | App, llvmpipe default (4 threads) | App, `LP_NUM_THREADS=2` | Gallery stress page, llvmpipe default | Gallery stress page, `LP_NUM_THREADS=2` | Target |
|---|---|---|---|---|---|
| GUI-thread stall, max | 29.5 ms | 30.7 ms | 23.4 ms | 16.3 ms | ≤ 100 ms |
| GUI-thread stall, 99th percentile | 13.5 ms | 16.2 ms | 4.9 ms | 11.1 ms | ≤ 20 ms |
| Frame interval, median / 99th percentile | 12.9 / 22.1 ms | 16.5 / 25.5 ms | 14.5 / **54.5 ms** | 11.7 / 18.5 ms | 99th ≤ 33 ms |
| Frame interval, max | 34.1 ms | 35.7 ms | 78.1 ms | 22.3 ms | |
| Lock hold, 99th percentile / max | 0.32 / 2.28 ms | 0.35 / 1.49 ms | 0.33 / 1.10 ms | 0.33 / 1.27 ms | reported; > 2 ms: review |
| CPU (one core = 100 %) | 240 % | 199 % | 159 % | 178 % | reported |
| Transforms / expected | 3001 / 3000 | 3000 / 3000 | 3000 / 2996 | 3004 / 3004 | |

* *Found:* the app meets the targets in both runs, llvmpipe's default included. A second run at the default, just before the commit, read a frame 99th percentile of 17.0 ms and a stall 99th percentile of 9.8 ms. The gallery's stress page, rerun at the default on the same idle machine, still misses as in §2.4: 1 % of its frames take over 54 ms. I have not found why the app's window fares better under the same contention: it is the larger of the two (1440 × 900 against 1280 × 800). CI gates on the 2-thread run either way (open question 18). At 2 threads, the app costs the GUI thread about 5 ms more at the 99th percentile than the stress page (the Inspector's meters, the status bar and the readout update with every transform). The one lock hold above 2 ms is in the 4-thread run, where the process uses 240 % of 4 cores: as in §2.4, it follows the oversubscription. No design review needed.
* **Checks:** CTest 25 of 25; the Qt Test totals 650 pass, 6 XFAIL, 3 skips (648 at the review; D63 added 2), counting `tst_chartrender`'s 6 under Xvfb; the offline runner bit-identical to `reference/qt5-linux-gcc13.json` (50 cases, 1800 arrays); a clean GCC build with no file above the warnings baseline; `tst_viewmodels` and `tst_setupflow` under ASan+UBSan with no report. That run found one leak, now fixed: quitting with Setup open left its sheet undeleted, because Setup closes from `aboutToQuit`, after the event loop has stopped running deferred deletions. The app and the test now run those deletions after `exec()` returns.
* **Setup's result:** after Finish, the Quick Test reads the transfer function of a 0 dB mic through the crosshair at 0.10, 0.12 and 0.13 dB at 125 Hz, 1 kHz and 8 kHz (D58), and the delay within one sample.
* **Known gaps, for Phase 4** (each also in DESIGN.md where it applies):
  * hovering a trace in a plot does not dim the others yet (§5.6); hovering its row does; done in Phase 4 (§4.4);
  * the shortcut sheet cannot be printed or exported as PDF yet (§12); done in Phase 4, as a PDF (§4.4);
  * the Inspector has no Analysis preset row until presets arrive (§5.4, §13); done in Phase 4 (§4.4);
  * check and radio boxes have a 1.6:1 outline (D60), for the accessibility pass; done in Phase 4 (§4.4).

---

## Phase 4: Compare, SPL, presets, `.osm` open, undo/redo, accessibility

### 4.1 Tasks

1. **Compare** (DESIGN.md §8). Choose Union Subtract or Diff by test: the difference must equal A(dB) − B(dB) at every bin. If neither does, a new engine operation is needed. That would count as a math change, so I would show you the test first.
2. **SPL panel** (§7), from `engine/analysis/levels` (T20). Plus Calibrate SPL (§16.2).
3. **Presets** (§13): I/O, layout, analysis; Manage presets; start-up preset.
4. **Opening `.osm` files from OSM 1.5.x:**
   * every item type;
   * v1.1 types shown and preserved (PARITY.md, general rule);
   * the single-snapshot and equaliser file shapes;
   * Export ▸ Session as OSM 1.5 file.
5. **Import and export** of snapshots: txt, cal, csv, frd, wav.
6. **Undo/redo** (§14) with `QUndoStack`, merged slider steps and named commands.
7. **Accessibility pass** (§17):
   * names, roles and descriptions;
   * focus order, F6 regions, the values table;
   * contrast at 200% scale;
   * VoiceOver and Narrator checks.
8. **Parity review:** go through PARITY.md row by row in the app. Then delete `qml/`, `src/chart/` and the other replaced `src/` files. *Done:* the review's gaps were built (D73–D75, and the window's full-screen state), and the old files went with the assets only they used (ARCHITECTURE.md §2).

### 4.2 Tests

* **`.osm` loading:**
  * the Phase 1 fixtures saved by OSM 1.5.2 load, and their data arrays match exactly;
  * a round trip (load → save → load) preserves every key, including v1.1 types;
  * a truncated or malformed file gives a plain-language error and never crashes (also run under ASan).
* **Own format:** a round trip, and readers ignore unknown keys.
* **Undo:** every undoable command undoes and redoes to identical state.
* **SPL:** values equal the engine meters (no formatting drift).
* **Compare:** the difference test above.
* **Accessibility (automated):**
  * a test walks the QML tree and fails on any interactive item without `Accessible.name`;
  * a script checks every `Theme` token pair against its contrast target (DESIGN.md §9.1);
  * a Qt Quick Test performs keyboard traversal.

### 4.3 Acceptance

* Every PARITY.md v1 row is present and checked.
* All tests pass on all three platforms.
* **Report:** the parity checklist with results, and the screen-reader check notes.

### 4.4 Progress

* **Compare's operation** (task 1): `tst_union` shows Subtract in the dB type gives A (dB) − B (dB) at every bin, within 10⁻⁵ dB, so no new engine operation is needed for the magnitude. Its phase is mirrored in about half the bins (U19, tests/README.md); until the fix was approved (open question 20), the difference trace showed magnitude only. Fix 21 is now applied, and the phase is right in every bin.
* **Undo/redo** (task 6): one history per session in `UndoViewModel`; every §14 command is a named step, Inspector fields merge (D65), and New session and Open clear it. The Setup assistant's changes are not a step (D64). `tst_undo` covers it (52 checks; tests/README.md). Loading a calibration file needed a way to put the old curve back: `Measurement::calibrationJSON()` and `setCalibrationJSON()`, the same code `toJSON()` and `fromJSON()` used, moved into two functions (the offline runner is still bit-identical). New measurements now follow Start and Stop instead of starting at once (D64).
* **Compare** (task 1): `CompareViewModel` picks A and B (§8), dims the other traces to 35 % and hides A or B for Before and After; its difference is a Union the view model owns, Subtract in the dB type, drawn in its own plot below Magnitude with a row in the crosshair readout, magnitude only until open question 20 (D66); since fix 21, a phase difference plot below Phase too (D76). "Keep difference as a trace" adds an undoable "Difference N". `tst_viewmodels` covers the choices, dimming and difference; `tst_setupflow` the readout row and the order of Esc. Two fixes on the way: Esc no longer leaves Compare from a rename field or a pinned crosshair, and a finished rename gives the keyboard focus back to the Traces list (the hidden field kept it, so S, C and Space did nothing until a click).
* **`.osm` files** (task 4): File ▸ Open takes OSM 1.5 sessions, single snapshots and equalisers; Export ▸ Session as OSM 1.5 file writes them back (§15, D67). Groups are taken apart into the list, named with their group, and rebuilt on saving. `tst_osmfiles` compares every fixture after a round trip, through both formats, key by key and value by value: no tolerance. The only differences are the ones OSM 1.5.2 makes itself (a snapshot's phase, U20, which neither settles nor needs a fix for v1), a measurement opening stopped, and the interface name when that interface is missing (with §3's banner). Fuzzing the fixtures under ASan and UBSan (1 927 files, each with one value changed) found values the engine loads without checking, which crashed it or allocated gigabytes; the app now refuses those files before loading anything, and a test row keeps each one. Opening OSM sessions showed a Phase 3 bug: a trace without coherence (a stopped measurement, a filter, a weighting curve) showed "−1%" as its quality; it now shows no badge, and `tst_setupflow` checks it.
* **SPL panel and Calibrate SPL** (task 2): `SplViewModel` gives each tile the engine's value for its meter (`analysis/levels`, T20), and `tst_spl` compares them exactly, Leq with an engine `LeqMeter` fed the same seconds (§4.2's "no formatting drift"). Calibrate SPL sets the gain with OSM's `applyAutoGain()`, as one undo step, from Measure ▸ Calibrate SPL…, the panel, its banner and Setup step ③ (§16.2, D68). Found on the way: the Phase 0 docs had OSM's "Offset" as the level offset that calibration sets, but it scales the reference input, and calibration sets the gain; the Inspector now calls it "Reference gain" (D68). OSM wrote THD+N below 1 % as 100 times its value in "‰" (U21); the panel writes percent, as open question 21 then settled. A `LeqMeter` must not be copied (its `math::Leq` tree points into itself): the first version crashed `tst_spl`, so `LeqMeter` is now non-copyable and each tile keeps its own on the heap. `tst_setupflow` calibrates from Setup and checks the panel in dB SPL, then dBFS after Undo.
* **Presets** (task 3): `PresetsViewModel` saves and loads the three kinds (§13, D69) through `PresetStore`, with Manage presets (rename, duplicate, delete, import, export) and the start-up preset. Loading I/O and analysis presets is one undo step; layouts are not (D14). A layout preset brings back each plot's ⋯ settings and range and the frequency range, which until now lasted only while the layout stayed (D57). Presets are checked with the `.osm` rules before loading (D67). `tst_presets` covers it (31 checks; tests/README.md), and `tst_setupflow` saves an analysis and a layout preset through the dialogs, loads the layout from the picker and checks the ranges, then duplicates and deletes in Manage presets. On the way: Setup's I/O preset now keeps the gain and reference gain; a damaged preset says so from every place that loads one, not only the palette; and the Inspector's preset menu no longer runs off the window's edge.
* **Import and export** (task 5): `ImportExportViewModel` decides each file's kind and separator from its extension and content (`app/persistence/importfile`) and calls the engine's readers, which are OSM's import code split from adding the snapshot, with no other change (`tst_import` compares them value for value with `SourceList::import()`). WAV headers are checked before the engine reads them, and what it read before it is added (D70). "Which column is which?" asks only for two evenly spaced columns. An import is an "Add 'name'" step with a colour slot of its own. Export ▸ Snapshot offers the formats the snapshot has data for; what it writes imports back within the 6 digits the text formats keep, and exactly for WAV. Export ▸ Plot image writes the plots at 2× with a legend. The text export's header names this app. One OSM quirk found: an impulse text file's header line becomes a sample (U22; fixed after open question 22 was approved). `tst_import` (61 checks, ASan and UBSan clean) and `tst_setupflow` cover it.
* **Accessibility** (task 7, §17, D71):
  * *Names:* `tst_setupflow::test_accessibleNames` walks the accessibility tree through Setup, the workspace in each layout, the Inspector, every popover, Compare, the SPL panel, and the dialogs and menus. It fails on any control that Tab reaches, or that has a control role, without a name, and on a combo or spin box named only by its value. It found the popovers and sheets unnamed (Qt can't name a popup, so `AppPopup` names the item that shows it), the values table and its header, and the test signal's button, which now reads "Test signal playing, Pink noise, −20 dBFS".
  * *Focus:* one 2 px `accent` ring in the window's overlay, shown after a key press and hidden at a click (D71). `test_keyboardOnly` checks it round the Setup controls and each F6 region, and that a click hides it.
  * *Contrast:* `cmake/check_contrast.py` runs in CTest and checks 88 pairs of §9.1 and §9.2. Field outlines are now 3.1:1 or more through the app's own style, `App.Style` (Fusion with five controls' outlines changed); error text has its own token, `criticalText`. The light theme's warning text is 4.51:1 on the light panel: it passes, with nothing to spare.
  * *Screen readers:* announcements through `Accessible.announce` for the test signal, banners and clipping (the test records them with `QAccessible::installUpdateHandler`); a text summary of the plots, as §17.2 describes; and Copy in the values table.
  * *Motion:* Qt 6.12 reports the OS's reduced-motion setting, and the Measuring pulse stops for it.
  * *Scaling:* screenshots of Setup and the workspace at 960 × 540 at 100 %, 150 % and 200 % (`SETUPFLOW_SIZE`, tests/README.md) found one problem: at the minimum size with a banner, the SPL panel's level strip shrank to its axis. It now shows only where it has 96 px.
  * *Found on the way:* the readout box's bindings looped when Compare's difference row came and went, printing a warning each time; they no longer do.
  * *Not done here:* VoiceOver and Narrator need a Mac and a Windows PC; their check is in the Phase 4 report.
* **Phase 3's gaps** (§3, Known gaps; D72): hovering a line in a plot now dims the other traces, as hovering its row does; `tst_chartgeometry` checks where the hover reads a line (exactly the values table's reading, the phase as drawn, an RTA bar's top) and which trace it finds (within 6 px, nothing past it, the one on top of two), and `tst_setupflow` moves the pointer onto the magnitude plot's line, off it and out of the plot. The shortcut sheet's Export PDF writes every shortcut to an A4 PDF, to print from a viewer: the print dialog would have needed Qt Widgets. `tst_viewmodels` checks the file and the banner when it can't be written.
* **Parity review** (task 8): every v1 row of PARITY.md was looked up in the app and its code, and each is checked by a test, apart from the log folder, which opens the desktop's file manager (PARITY.md §9). The review found five gaps, now built: the wavelength calculator and the sine's octave steps (D73); the plot settings OSM's chart properties had, Set range… and pinch (D74); the device-lost banner (D75); and the full-screen window state. Tests for rows that had none found two faults, now fixed: the sweep duration and the even channels' polarity read back stale for a moment after a change, and a double-click to reset a plot pinned the crosshair. `tst_viewmodels::commands` now also checks that no two commands share a key. Then `qml/`, `src/`, the shaders and the OSM images and fonts only they used were deleted (ARCHITECTURE.md §2); a clean configure and build pass without them.
* **Checks:** CTest 32 of 32; the Qt Test totals 926 pass, 7 XFAIL, 3 skips (923 and 9 at the review; fixes 21 and 22 then removed two XFAILs and added three rows), counting `tst_chartrender`'s 7 under Xvfb; the offline runner bit-identical to `reference/qt5-linux-gcc13.json` (50 cases, 1800 arrays); a GCC build with no file above the warnings baseline; qmllint with no new warning in either QML module (App.Ui 21, one fewer than before Phase 4; App.Style 0); `tst_setupflow` in full under Xvfb and offscreen; `tst_viewmodels`, `tst_simulated`, `tst_chartrender`, and after the fixes `tst_union` and `tst_import`, under ASan+UBSan with no report (`tst_chartrender` without leak detection, as the GL driver's allocations are not the app's).
* **Screen readers:** not checked. VoiceOver needs a Mac and Narrator a Windows PC, and this machine has neither. What can be checked here is: every control Tab reaches has a name and role (`test_accessibleNames`), the announcements are sent (recorded through `QAccessible::installUpdateHandler`), and focus moves through every region by keyboard (`test_keyboardOnly`). What a reader then says, and in which order, needs a person at each machine; DESIGN.md §17 lists what to listen for.
* **Open questions for this review, answered:** 20, 21 and 22 yes, 23 no. Fix 21 (U19) makes Union's Subtract and Diff phase right, and Compare shows the phase difference in a plot of its own below Phase (D76); it changes no offline-runner array. Fix 22 (U22) skips an impulse text file's header. THD+N stays in percent (D68). U20 is left for v1.1, still an expected failure.


---

## Phase 5: packaging in CI

Packaging runs only in CI release jobs, triggered by a tag or by hand. It never publishes: artifacts are uploaded to the workflow run. Creating a GitHub release is your step, or I ask first.

| Platform | Steps |
|---|---|
| macOS | Universal build (`CMAKE_OSX_ARCHITECTURES="arm64;x86_64"`, with universal Qt from install-qt-action) → `macdeployqt` → ad-hoc code signing, inside out (frameworks and plugins, then the app; `codesign -s -`) → `.dmg` with `hdiutil`. The README explains how to open an app that is not notarised. |
| Windows | `windeployqt` → Inno Setup installer (version pinned and installed in the job, not taken from whatever the runner image has) → portable `.zip` of the same folder. ASIO is built in from `third_party/asiosdk/`. The installer's information page (the licence and notices; D81) and the zip's notices include the ASIO SDK licence and attribution. |
| Linux | Build on the oldest supported Ubuntu runner (for glibc compatibility) → AppImage with `linuxdeploy` + `linuxdeploy-plugin-qt` + `appimagetool`. Each tool is downloaded from a fixed release URL and checked against a committed SHA-256. The job fails on mismatch. |

Every package includes `LICENSE` (GPL-3.0) and the third-party notices (DESIGN.md §16.1).

**ASIO Usage Guidelines in documentation** (ARCHITECTURE.md §8): the README, the release notes and any manual that mention ASIO write the first use as "ASIO®", show the ASIO Compatible logo (or the attribution where there is no room), and carry "ASIO is a registered trademark of Steinberg Media Technologies GmbH.". The Phase 5 branding check also verifies that Windows packages contain this attribution.

**Branding check, a CI step on every package:** search the installer metadata, the bundle `Info.plist`, the `.desktop` file, the AppStream data and the app's strings for "Open Sound Meter" and "opensoundmeter". Only these are allowed: the About attribution, the original project's URL, the `.osm` file-format mentions (DESIGN.md D15), and the remote API's identifier (D23), which is in the engine's strings. No OSM icon may be in any package. How the check reads a package is D82.

**Acceptance:** all three packages build in CI from a clean checkout. Each installs and starts on a clean machine: a CI smoke test starts the app with `--version`, and a manual install check runs on your machines. The branding check passes.

---

## Risks

| Risk | Effect | Mitigation |
|---|---|---|
| Qt 6.12 not installable here (open question 4), or install-qt-action/aqtinstall lagging behind 6.12 | Slow iteration, or no Qt 6 at all | Ask for the hosts at Phase 1 start; otherwise CI-only builds. Pin the action and Qt version; fall back to aqtinstall directly in CI. |
| Floating-point differences between compilers and architectures | Parity check is not bit-identical off Linux | Exact match is required only on the reference platform. Elsewhere, compare within the justified test tolerances and explain each difference. |
| Scene-graph lines built on the CPU cost more than expected with 4 × FFT 16384 traces | Interface stalls | Banding reduces points to ~12 per octave before building vertices. Reuse buffers. Measure in Phase 2, before screens depend on it. |
| Render-thread lock contention with the 80 ms compute threads | Dropped frames | Measure lock hold time in Phase 2. Double buffering per source is the fallback; it is a threading change, so it would be shown to you first. |
| WASAPI shared mode cannot set the sample rate | Setup step ① cannot offer rates on Windows without ASIO | Show the rate read-only with the explanation (DESIGN.md §6.1). Exclusive mode is not in v1. |
| ASIO SDK terms (logo, notice, redistribution) | Packaging changes, or ASIO left out | Read on 2026-12-20 (SDK 2.3.5): GPLv3 option, logo and attribution rules recorded in ARCHITECTURE.md §8. A later SDK version may change the guidelines, so re-read them when updating. |
| Headless rendering in CI (llvmpipe, WARP) behaves differently from real GPUs | Smoke tests miss driver issues | Smoke tests only. Manual checks on real machines each phase. |
| Remote protocol tied to `Q_PROPERTY` names | A rename silently breaks the iOS companion | Snapshot test (T15) fails CI on any change. |
| Music-Noise and other assets with unknown licences | Cannot ship them | Not shipped unless cleared (ARCHITECTURE.md §9). |
| The brief's "2020-era laptop" is not available to me | Performance bar cannot be confirmed by me alone | `--benchmark` for you to run (open question 7). |
| CI minutes: three platforms, sanitizers, parity, packaging | Slow or costly CI | Packaging only on tags or by hand. Sanitizers and parity on Linux only. Cache Qt. |
