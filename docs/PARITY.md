# Feature parity with Open Sound Meter 1.5.2

This lists every feature the old QML interface offers (`qml/`, 67 files, on branch `tests-ci`; deleted on `v2` after the Phase 4 review) and decides what happens to it:

* **v1**: in the first release.
* **v1.1**: planned next. The engine keeps the code, and v1 can still open, display and save files that use the feature.
* **dropped**: not carried over.

"Old location" names the QML file or menu where the feature lived, so it can be checked against the old app. The new interface does not copy code from `qml/`.

**General rule for files.** v1 opens every item type an OSM 1.5.x `.osm` file can contain. Where the v1 interface cannot edit a type yet, it shows the trace with name, colour and visibility, and the inspector reads "Editing this kind of trace comes in a later version". Saving keeps all of its data.

## 1. Project and files

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| New project (reset to one measurement) | File ▸ New | v1 | "New session" in the command palette and File menu; asks to save unsaved changes. |
| Open `.osm` project | File ▸ Open, Ctrl+O | v1 | Required by the brief. Also opens the single-snapshot and equaliser `.osm` shapes. |
| Save project | File ▸ Save, Ctrl+S | v1 | Saves the new session format. "Save as .osm" is kept in File ▸ Export for sharing with OSM users. |
| Recent projects, clear list | File ▸ Recent projects | v1 | File ▸ Open recent. There is no start screen: first launch opens the Setup assistant (DESIGN §2). |
| Import transfer function (txt/cal, csv) | File ▸ Import, Ctrl+I | v1 | Common for comparing with manufacturer data. Opens as a snapshot. |
| Import impulse (txt, csv, wav) | File ▸ Import | v1 | Same import dialog, file type detected from the extension and content. |
| Export snapshot (osm, cal, txt, csv, frd, wav) | Stored properties ▸ export | v1 | Needed to move data into EQ and processor software. |
| Export equaliser (osm) | Equalizer properties | v1.1 | Comes with the Tune view. |
| Autosave every 30 s, reopen last session after a crash | `AutoSaver` (silent reload at start) | v1 | Same interval. Recovery asks first ("Restore the session from 21:14?") instead of reloading silently. |
| Ask before quitting | window close dialog | v1 | Only when there are unsaved changes. |
| Save chart as image | each plot's properties ▸ image button | v1 | "Export image" on the plot stack (PNG of the visible plots). |

## 2. Trace types (OSM "sources")

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| Measurement (live transfer function / spectrum) | `source/Measurement*.qml`, Ctrl+A | v1 | Core. |
| Snapshot of a measurement ("Store") | Measurement ▸ Store, Ctrl+C | v1 | "Store snapshot", S key. |
| Store all measurements | Ctrl+X | v1 | Shift+S. |
| Average of several traces (Union "Average") | `source/Union*.qml` | v1 | Traces panel: select several ▸ "Average". |
| Difference A − B (Union "Diff" / "Subtract") | `source/Union*.qml` | v1 | Compare view. |
| Union "Sum", "Min", "Max", "Apply" and the complex-number modes (Vector, Polar, dB, Power), up to 10 inputs | `source/UnionProperties.qml`, Ctrl+M | v1.1 | Advanced "Math trace". v1 opens and draws them from `.osm` files. "Apply" (apply a filter to a measurement) belongs with the Tune view. |
| Filter trace (Butterworth, Linkwitz-Riley, Bessel LP/HP, all-pass, peak, shelves, notch, band-pass; order, Q, gain, delay, polarity) | `source/Filter*.qml`, Ctrl+F | v1.1 | Basis of the virtual EQ, target curves from filters (#125) and crossover alignment. |
| Equaliser (a group of filters, summed) | `source/Equalizer*.qml`, Ctrl+E | v1.1 | Tune view. |
| Drag EQ points on the magnitude plot | `EQPoints.qml` (when an equaliser is selected) | v1.1 | Becomes the Tune view's virtual EQ. |
| Windowing trace (time- or frequency-domain window of another trace; FFT 8–16, LTW 1–3) | `source/Windowing*.qml` | v1.1 | Specialist analysis; v1 opens and draws it. |
| Standard line (equal-loudness contour at N phon, weighting curves A/B/C, flat) | `source/StandardLine*.qml`, Ctrl+L | v1.1 | Folded into target curves (#125). |
| Groups (folders of traces, nested, drag into and out of a group) | `source/Group*.qml`, Ctrl+0 | v1.1 | v1 shows a group's members as a flat list with the group name as a prefix, and saves the grouping back unchanged. Folders in the Traces panel come later. |
| Remote traces (from another instance over the network) | `source/RemoteItem*.qml` | v1.1 | Part of the remote connection. |
| Target trace (presets Default, Immersive studio, Headphones, Car; tolerance width, offset, editable points; shown on magnitude and RTA) | `TargetTrace*.qml`, Ctrl+T | v1.1 | Merged with target curves made from filters (#125), so there is one target feature, not two. |
| Show hidden traces | Ctrl+5 | v1 | Visible "Show hidden" filter in the Traces panel (Shift+H). |
| Clone trace | trace row button | v1 | "Duplicate" (Ctrl+D) in the row menu, the Edit menu and the command palette. |
| Delete trace | trace row button, swipe left | v1 | Visible delete button, Delete key, undoable. The swipe gesture is dropped (hidden). |
| Reorder traces (press and hold, then drag) | `SourceLayout.qml` | v1 | A visible drag handle; Alt+↑/↓ from the keyboard. |
| Per-trace colour picker | every properties panel | v1 | Colourblind-safe palette first; custom colour available. |
| Per-trace name | every properties panel | v1 | Editable in the row (double-click or F2) and in the inspector. |
| Notes on a snapshot | Stored properties | v1 | Inspector. |
| Snapshot adjustments: gain, delay, polarity, flip magnitude ("inverse"), ignore coherence | Stored properties | v1 | Inspector ▸ Advanced. Gain and delay also in Basic for snapshots. |

## 3. Measurement settings

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| Audio input device | Measurement properties | v1 | Set in the Setup assistant; changeable in the inspector. |
| Measurement channel, reference channel | Measurement properties | v1 | Setup assistant step b, with live meters. |
| "Loop" reference (generator signal used directly, no cable) | reference channel list | v1 | Offered in Setup as "No loopback cable (internal reference)", with a note that a cable is more accurate because it includes the interface's own latency. |
| Transform mode FFT 2¹⁰–2¹⁶ | Measurement properties | v1 | Basic: "Resolution: Fast / Balanced / Detailed" (DESIGN.md §5.4) with the real FFT size shown; Advanced: exact size. |
| Transform mode LTW (log time window) | Measurement properties | v1 | Advanced. |
| Window function (Rectangular, Hann, Hamming, Flat Top, Blackman-Harris, HFT223D, Exponential) | Measurement properties | v1 | Advanced. Hann default, as in OSM. |
| Averaging off / LPF (0.25, 0.5, 1 Hz) / FIFO (count) | Measurement properties | v1 | Basic shows "Averaging: Off / Short / Medium / Long", which are Off and OSM's low-pass 1, 0.5 and 0.25 Hz settings. Long (0.25 Hz) is the default, as in OSM. Advanced shows the type, the exact value and FIFO (DESIGN.md D8). |
| Reset averages | Ctrl+R, properties button | v1 | Measure menu, Inspector ▸ Advanced, R key. Like OSM's, it also resets the level meters and Leq. |
| Manual delay | Measurement properties | v1 | Inspector ▸ Advanced, in ms and samples. |
| Estimated delay display and "apply estimated delay" | properties, Ctrl+9 | v1 | Setup assistant step d; "Find delay" button in the inspector; status bar shows the measured delay. |
| Polarity inversion | Measurement properties | v1 | Advanced. |
| Gain (dB) | Measurement properties | v1 | Advanced. |
| Offset (gain of the reference input; OSM's "reference offset") | Measurement properties | v1 | Inspector ▸ Advanced ▸ "Reference gain". Not part of SPL calibration, which sets Gain (DESIGN.md D68). |
| Auto gain for a 94 dB calibrator | Measurement properties ▸ "94 dB" | v1 | "Calibrate SPL…" dialog: play a 94 dB (or 114 dB) calibrator into the mic, press Calibrate. It sets the measurement's gain with OSM's `applyAutoGain()` (DESIGN.md §16.2, D68). |
| Microphone calibration file (load, enable) | Measurement properties | v1 | Setup assistant step b (optional) and inspector. |
| Input filter on the measurement input (Z, A, C, notch, BPF 100, LPF 200) | Measurement properties | v1 | Advanced. |
| Active on/off checkbox per measurement | trace row | v1 | Pause/resume per measurement (row menu); the global Start/Stop covers the common case. |
| Error state (device lost) | Measurement row | v1 | Shown as a banner with a plain-language message: measuring stops, and Reconnect starts it again once the interface is back (DESIGN §3, D75). |

## 4. Generator

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| On/off | sidebar switch, Ctrl+G | v1 | Toolbar: obvious "Noise playing" state and big Stop button. Shortcut G. |
| Level (dB) | sidebar, Generator properties | v1 | Toolbar slider and value. |
| Pink, White, Sine, Sine sweep | Generator properties | v1 | Basic choices. |
| Brown, Burst, MLS+, Sine burst | Generator properties | v1 | Under "More signals". |
| Music-Noise | Generator properties | v1 if licensed | The WAV files' licence is not stated in the repository; included only if the upstream author confirms it may be redistributed. Otherwise dropped. |
| M-Noise™ | compiled, not offered | dropped | Not offered by OSM either; trademark and EULA. |
| Sine frequency, octave up/down | Generator properties | v1 | Sine settings popover: Octave down and Octave up, each disabled where it would leave 1 Hz–24 kHz, as in OSM. |
| Sweep start/end frequency and duration | Generator properties | v1 | |
| Output device and channels | Generator properties | v1 | Setup assistant step b. |
| Invert polarity on even channels | Generator properties | v1 | Advanced (generator popover). |
| Control a remote generator | Generator properties ▸ Controlled generator | v1.1 | Remote connection. |

## 5. Charts

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| 1, 2 or 3 stacked charts, each with its own type | top bar, Ctrl+1–3 | v1 | Replaced by layouts: Transfer function (magnitude, phase, coherence), RTA + SPL, Impulse, Spectrogram, and Custom (pick up to 4 plots). Ctrl+1–5 switch layouts. |
| Magnitude | chart type | v1 | |
| Phase (wrap range ±180° / 0–360°, rotate) | chart type | v1 | Rotate and range under the plot's settings. |
| Coherence (normal, squared, SNR; threshold line) | chart type | v1 | Default: normal with a threshold line. Squared and SNR in plot settings. |
| Spectrum / RTA (line, bars, lines; dBFS, SPL, phon; show and hold peaks) | chart type | v1 | Line and bars; "lines" is not carried over (DESIGN D74). Phon scale: v1.1 (needs the equal-loudness work done for target curves). |
| Impulse (linear or log Y, normalise) | chart type | v1 | |
| Step response | chart type | v1 | Custom layout. |
| Group delay | chart type | v1 | Custom layout. |
| Spectrogram (one source; min/mid/max dB; pause) | chart type | v1 | Plot settings: the colours' bottom and top levels, and Pause. The inferno map has no mid point (D74). |
| Level over time (type, weighting, time; dBFS/SPL; pause) | chart type "Level" | v1 | Custom layout and the SPL view's history strip. dB SPL once calibrated, else dBFS (D68). |
| Numeric meters grid (rows × columns; RMS, Peak, Crest, THD+N, Time, Leq, Gain, Delay; A/B/C/Z; Fast/Slow, Leq 1–120 min; threshold; peak hold; reset) | chart type "Numeric", `SPL/*` | v1 | SPL view (DESIGN.md §7). |
| Phase delay, crest factor, Nyquist | "Experiment functions" only | v1.1 | Experimental in OSM; not needed for the v1 workflows. |
| Magnitude "Impedance" mode (sensor resistor) | Magnitude properties | v1.1 | Specialist (loudspeaker impedance). |
| Magnitude "Linear" mode, invert Y | Magnitude properties | v1 | Plot settings. |
| Coherence as alpha channel, coherence threshold | Magnitude/phase/group delay properties | v1 | Plot settings ("Fade low-coherence data"), on by default for phase. |
| Points per octave (off, 1–48) per chart | each chart's properties | v1 | One smoothing control on the plot stack: 1/3 to 1/48 octave and Off (DESIGN.md §5.3). |
| Axis ranges (x from/to, y from/to) | each chart's properties | v1 | Scroll/pinch zoom, drag to pan, double-click reset, plus "Set range…" for exact values. |
| Show only selected traces, per chart | each chart's properties | dropped | Replaced by the global show/hide toggle per trace. Per-plot filtering made it hard to tell why a trace was missing. |
| Crosshair with X/Y value | `Chart.qml` cursor | v1 | Extended: values of every visible trace at the cursor frequency. |
| Wheel zoom, touch gestures, double-click reset | `Chart.qml` | v1 | Plus pinch on trackpads and touchscreens. |
| Right-click wavelength calculator (frequency → period, wavelength, ½ wavelength; metres/feet; speed of sound) | `Calculator.qml`, Ctrl+W | v1 | The crosshair readout shows period and wavelength. A "Wavelength calculator" dialog is in Help and the command palette. Nothing is hidden behind right-click. OSM's air-temperature field is not carried over: the speed of sound is 343 m/s (D9). |
| Target trace overlay | Ctrl+T | v1.1 | See target curves. |

## 6. Application

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| Dark mode | View ▸ Dark Mode, Ctrl+D | v1 | Dark by default, light theme available; follow-system option. |
| Keyboard shortcut sheet | Help ▸ Shortcuts, F1 | v1 | Generated from the actual bindings (`?` and F1). |
| About | Help ▸ About, F2 | v1 | New text: "Based on Open Sound Meter by Pavel Smokotnin" with a link to the original project, licence, versions. The old "pay what you want" text, App Store link and QR code are dropped (OSM branding). |
| Check for updates | Help ▸ Check for update, F3 | dropped (v1.1: own) | Calls `api.opensoundmeter.com`. A replacement that checks this project's own releases, opt-in, can come later. |
| "Experiment functions" switch | View menu | dropped | No hidden feature tier: features are either in a version or planned. |
| Hide menu bar | `Appearance.showMenuBar` | dropped | One window with a toolbar; the native menu bar stays on macOS. |
| Restore window size, position, full screen | `Appearance.visibility` | v1 | Saved on quit, with maximized; there is no full-screen command of its own (the platform's window controls). |
| Show About on first start | `Appearance.showAboutOnStartup` | replaced | The first start opens the Setup assistant. |
| Notifications (errors, device lost) | `Message.qml` via `Notifier` | v1 | Inline banners with a plain-language message and an action button. |
| Log file | `logger` | v1 | Help ▸ "Show log folder". |
| Remote server (publish traces, allow remote generator control) and client (receive remote traces) | `RemoteProperties.qml` | v1.1 | Remote connection to the iOS companion app. The engine keeps the code compiled and tested. |

## 7. Platform

| Feature | Old location | Target | Reason / notes |
|---|---|---|---|
| macOS (Intel), Windows x64, Linux x64 | `OpenSoundMeter.pro` | v1 | macOS becomes a universal binary (Intel and Apple Silicon). |
| iOS (file dialog plugin, AudioSession) | `src/filesystem`, `audiosession.mm` | dropped | Not a target of this app. |
| Metal renderer | `src/chart/metal` | dropped | Replaced by scene-graph charts, which use Metal through Qt's graphics layer. |
| OpenGL renderer | `src/chart/opengl` | dropped | Same. |
| ASIO (only when the SDK sits next to the source) | `OpenSoundMeter.pro` | v1 | Built in CI with Steinberg's ASIO SDK 2.3.5 under its GPLv3 option, with the logo and attribution its Usage Guidelines ask for (ARCHITECTURE.md §8). |
| PipeWire / JACK | — | v1.1 | ALSA meanwhile (works through PipeWire's ALSA layer). |
| AppImage post-link step in every Linux release build | `linuxdeployosm.sh` | replaced | Packaging runs only in CI (PLAN Phase 5). |

## 8. Keyboard shortcuts in OSM 1.5.2, and their v1 equivalents

| OSM | Action | v1 |
|---|---|---|
| Ctrl+S / O / I | save / open / import | same |
| Ctrl+A | add measurement | Ctrl+Shift+N "New measurement" (Ctrl+A stays select-all in lists) |
| Ctrl+M / L / F / E / 0 | add math source / loudness line / filter / equaliser / group | v1.1 with those features |
| Ctrl+X | store all measurements | Shift+S |
| Ctrl+C | store current measurement | S (Ctrl+C stays copy) |
| Ctrl+R | reset averages | R |
| Ctrl+9 | apply estimated delay | D "Find delay" |
| Ctrl+G | generator on/off | G |
| Ctrl+1–3 | 1–3 charts | Ctrl+1–5 layouts |
| Ctrl+5 | show hidden sources | Shift+H toggles "Show hidden" in the Traces panel (not Ctrl+H: Cmd+H hides the app on macOS) |
| Ctrl+W | wavelength calculator | command palette (Ctrl+W stays close window) |
| Ctrl+D | dark mode | View ▸ Theme and the command palette (Ctrl+D becomes Duplicate) |
| Ctrl+T | target trace | v1.1 |
| F1 / F2 / F3 | shortcuts / about / update | F1 and `?` shortcuts; About in the Help menu; update check dropped |
| — | — | new: Space start/stop, Ctrl/Cmd+K command palette, Ctrl/Cmd+Z / Shift+Z undo/redo |

v1 keeps the OSM meaning of a shortcut where it does not clash with a platform convention (copy, select all, close window). Single-letter shortcuts (S, R, D, G) work only when no text field has focus.

## 9. Phase 4 review: the v1 rows, checked

PLAN.md §4.1 step 8. Each v1 row above was looked up in the app and its code, and is present, with the changes its Notes give. "Checked by" names the tests that exercise it; the totals and tolerances are in tests/README.md. The review found five gaps, now built: the wavelength calculator and the sine's octave steps (D73); the plot settings OSM's chart properties had, Set range… and pinch (D74); the device-lost banner (D75); and the full-screen window state. Writing tests for the rows that had none found two faults, now fixed: the sweep duration and even-channel polarity read back stale, and a double-click reset pinned the crosshair.

| § | Row | Checked by |
|---|---|---|
| 1 | New project | `tst_undo::historyEndsWithTheSession`, `tst_osmfiles` (New session before each open) |
| 1 | Open `.osm` project | `tst_osmfiles::opensEveryItemType`, `exportGivesBackWhatOsmDoes`, `damagedFilesSayWhatIsWrong`; `tst_setupflow::test_osmSession` |
| 1 | Save project | `tst_viewmodels::sessionRoundTrip`; `tst_osmfiles::ownFormatKeepsEveryType`, `saveNeverWritesTheOsmFile` |
| 1 | Recent projects, clear list | `tst_viewmodels::sessionRoundTrip`, `commands` |
| 1 | Import transfer function | `tst_import::readersMatchImport`, `guess`, `unclearAsks`; `tst_setupflow::test_importExport` |
| 1 | Import impulse | `tst_import::readersMatchImport`, `wav`, `wavValues`, `impulseHeaderIsNotASample` (U22, fixed by fix 22) |
| 1 | Export snapshot | `tst_import::exportFormats`, `roundTrip`, `wavRoundTrip`; `tst_osmfiles` (a snapshot file) |
| 1 | Autosave, reopen after a crash | `tst_viewmodels::restoreLastSession`, `recoveryAfterACrash` |
| 1 | Ask before quitting | `tst_setupflow::test_osmSession` (Unsaved changes on close, Cancel) |
| 1 | Save chart as image | `tst_setupflow::test_importExport` |
| 2 | Measurement | `tst_viewmodels::measuringAndPause`; `tst_setupflow::test_tuneSystem` |
| 2 | Snapshot ("Store") | `tst_undo` row "store snapshot" |
| 2 | Store all | `tst_undo` row "store all" |
| 2 | Average of several traces | `tst_viewmodels::averageAndDependents`; `tst_undo` row "average" |
| 2 | Difference A − B | `tst_viewmodels::compareDifference`, `compareChoosesAAndB`; `tst_union` (U19, fixed by fix 21); `tst_setupflow::test_keyboardOnly` (the phase difference plot and readout row, D76) |
| 2 | Show hidden traces | `tst_viewmodels::sectionsAndOrder`; `tst_undo` row "show all" |
| 2 | Clone trace | `tst_undo` row "duplicate"; `tst_viewmodels::duplicateNames` |
| 2 | Delete trace | `tst_undo` rows "delete …", `undoneDeletionComesBackMeasuring` |
| 2 | Reorder traces | `tst_undo` row "move" |
| 2 | Colour | `tst_viewmodels::slotsFollowTheEntity`; `tst_undo` rows "colour slot", "custom colour" |
| 2 | Name | `tst_undo` rows "rename …"; `tst_viewmodels::duplicateNames` |
| 2 | Notes on a snapshot | `tst_undo` row "notes" |
| 2 | Snapshot adjustments | `tst_undo` rows "snapshot gain", "snapshot delay", "snapshot polarity", "flip magnitude", "ignore coherence" |
| 3 | Audio input device | `tst_viewmodels::setupTuneSystem`; `tst_presets::ioSavesAndLoads`, `ioWithoutItsInterface` |
| 3 | Measurement and reference channels | `tst_undo` rows "mic", "reference: …"; `tst_setupflow::test_tuneSystem` |
| 3 | "Loop" reference | `tst_undo` row "reference: internal"; `tst_viewmodels::findDelayOnTheLoopback` |
| 3 | FFT 2¹⁰–2¹⁶ | `tst_undo` rows "resolution", "FFT size"; the engine's own tests |
| 3 | LTW | `tst_undo` row "FFT size" (the log time window); the offline runner's LTW cases |
| 3 | Window function | `tst_undo` row "window"; `tst_windowfunction` |
| 3 | Averaging | `tst_undo` averaging rows; `tst_viewmodels::averagingSettleTimes`; `tst_averaging` (U16 an expected failure) |
| 3 | Reset averages | `tst_viewmodels::playResetsWhichAverages`, `playResetsAveragesAfterItsFade` |
| 3 | Manual delay | `tst_undo` row "delay" |
| 3 | Estimated delay, apply | `tst_viewmodels::findDelayOnTheLoopback`, `findDelayWithoutSignal` |
| 3 | Polarity | `tst_undo` row "polarity" |
| 3 | Gain | `tst_undo` row "gain" |
| 3 | Offset (reference gain) | `tst_undo` row "reference gain" |
| 3 | Auto gain for a 94 dB calibrator | `tst_spl::calibratedMeansGainSet`, `calibrateIsOneUndoStep`; `tst_setupflow::test_splPanel` |
| 3 | Microphone calibration file | `tst_undo` rows "load calibration", "load another calibration", "stop using calibration" |
| 3 | Input filter | `tst_undo` row "input filter"; `tst_filtersource` |
| 3 | Active on/off | `tst_viewmodels::measuringAndPause` |
| 3 | Error state (device lost) | `tst_viewmodels::deviceLostStopsMeasuring` |
| 4 | On/off | `tst_viewmodels::playResetsAveragesAfterItsFade`, `setupTuneSystem` |
| 4 | Level | `tst_viewmodels::setupTuneSystem`; `tst_setupflow::test_levelCheck` |
| 4 | Pink, White, Sine, Sine sweep | `tst_viewmodels::generatorSettingsReachTheEngine`; `tst_generators` |
| 4 | Brown, Burst, MLS+, Sine burst | as above |
| 4 | Sine frequency, octave up/down | `tst_viewmodels::sineOctaveSteps`; `tst_setupflow::test_accessibleNames` |
| 4 | Sweep start/end and duration | `tst_viewmodels::sineOctaveSteps`, `generatorSettingsReachTheEngine` |
| 4 | Output device and channels | `tst_viewmodels::setupTuneSystem`; `tst_presets::ioSavesAndLoads` |
| 4 | Invert polarity on even channels | `tst_viewmodels::generatorSettingsReachTheEngine` |
| 5 | 1–3 stacked charts | `tst_setupflow::test_accessibleNames` (each layout); `tst_presets::layoutSavesAndLoads` |
| 5 | Magnitude | `tst_chartgeometry`; `tst_chartrender::magnitudeIsDrawnAtItsValue` |
| 5 | Phase | `tst_chartgeometry`; `tst_setupflow::test_plotSettings` (rotation, range) |
| 5 | Coherence | `tst_chartgeometry`; `tst_setupflow::test_plotSettings` (threshold) |
| 5 | Spectrum / RTA | `tst_chartgeometry`; `tst_bandlevels` |
| 5 | Impulse | `tst_timecurves` (linear, log, normalised) |
| 5 | Step response | `tst_timecurves` |
| 5 | Group delay | `tst_chartgeometry`; `tst_bandlevels` (U14, U15 expected failures, open question 14) |
| 5 | Spectrogram | `tst_chartrender::spectrogramShowsTheLevel`, `spectrogramPausesAndRestarts`; `tst_setupflow::test_plotSettings` |
| 5 | Level over time | `tst_chartrender::levelHistoryIsDrawn`; `tst_setupflow::test_plotSettings`; `tst_levels` |
| 5 | Numeric meters (the SPL panel) | `tst_spl`; `tst_setupflow::test_splPanel`; `tst_meter` |
| 5 | Magnitude "Linear", invert Y | `tst_chartgeometry` |
| 5 | Coherence as alpha, threshold | `tst_chartrender::lowCoherenceFadesToTheFloor`; `tst_chartgeometry::firstSegmentsFadeWithTheBandMeans` |
| 5 | Points per octave | `tst_chartgeometry`; `tst_ppobands` |
| 5 | Axis ranges | `tst_setupflow::test_plotSettings` (Set range…) |
| 5 | Crosshair | `tst_chartgeometry` (the hover's reading); `tst_setupflow::test_tuneSystem` (Setup's result read through it) |
| 5 | Wheel zoom, touch, double-click reset | `tst_setupflow::test_plotSettings` |
| 5 | Wavelength calculator | `tst_viewmodels::wavelengthCalculator`; `tst_setupflow::test_accessibleNames` |
| 6 | Dark mode | `tst_viewmodels::themeRecoloursSlotsOnly`; `cmake/check_contrast.py` (both themes) |
| 6 | Keyboard shortcut sheet | `tst_viewmodels::commands`, `shortcutSheetExportsAsPdf` |
| 6 | About | `tst_setupflow::test_accessibleNames` (opened and named); the credit text read in its screenshot |
| 6 | Restore window size, position, full screen | `tst_viewmodels::windowStateRoundTrip` |
| 6 | Notifications | `tst_viewmodels::deviceLostStopsMeasuring`; `tst_spl::bannerAndCommand`; `tst_setupflow::test_accessibleNames` (announcements) |
| 6 | Log file | the code only: Help ▸ Show log folder opens the desktop's file manager, which a test cannot see |
| 7 | macOS, Windows, Linux | Linux here; macOS and Windows in CI, which runs once you push |
| 7 | ASIO | the Windows CI build; not built here (no Windows) |

The §8 shortcuts are each registered (`AppViewModel`'s commands), and `tst_viewmodels::commands` checks that no two commands share a key.
