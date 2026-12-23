# Interface design

This describes every v1 screen as a text wireframe, plus the rules behind them. It is the reference for Phases 3 and 4 of `docs/PLAN.md`. Feature scope comes from `docs/PARITY.md` and code structure from `docs/ARCHITECTURE.md`.

The app is called RigTune (PLAN.md open question 2; what follows from the name is D77). The interface and installers never show the Open Sound Meter name or logo. The only exception is the About screen's attribution (§16.1).

Wireframes use logical pixels at 100% scale. They show layout and content, not final styling. `[Button]` is a button, `[Choice ▾]` a drop-down, `( ) / (•)` a radio button, `[✓]` a checkbox, `━━●━━` a slider, and `▮▮▮▯▯` a level meter.

Where the brief leaves a choice open, this document takes the simpler option and records it in §19 ("Decisions taken"), numbered D1, D2, and so on.

---

## 1. Principles and how they are applied

| Principle (from the brief) | What it means in this design |
|---|---|
| One main window; the next step is always visible | All work happens in one window. Dialogs exist only for short tasks (Setup assistant, Calibrate SPL, Export, Preferences, About). Every empty state names its next step and has a button for it (§5.9). |
| Plain language first | Labels describe the job, not the algorithm: "Resolution", not "Transform mode"; "Smoothing", not "Points per octave"; "Test signal", not "Generator". Technical terms stay available in Advanced sections and tooltips. The glossary is §18. |
| Good defaults | Defaults are OSM 1.5.2's measurement defaults (FFT 16384, Hann window, low-pass averaging at 0.25 Hz, 1/12-octave smoothing, coherence threshold 0.7), so results match what OSM users expect. Only the test-signal start level is quieter (§5.1). |
| Nothing important only in right-click menus | Every action has a visible control: a button, a `⋯` menu button, the menu bar or the command palette. Right-click opens the same `⋯` menu as a shortcut. |
| Dark theme default, plus light | §9. A third option, "Follow system", is available. |
| Readable at arm's length | Base text is 14 px. Status-bar numbers are 15 px and SPL numbers 72 px. The crosshair readout is 14 px with tabular figures. The interface can be scaled to 200% (§17.3). |

---

## 2. Window map

```
┌─────────────────────────────────────────────────────────────────────────────────────────────┐
│ Menu bar (native on macOS, in the window on Windows and Linux)                              │
├─────────────────────────────────────────────────────────────────────────────────────────────┤
│ Toolbar (48 px): measuring · test signal · layout · store snapshot · setup · search         │
├───────────────┬─────────────────────────────────────────────────────────────┬───────────────┤
│ Traces panel  │ Plot stack                                                  │ Inspector     │
│ (330 px, D59, │ (fills the rest; plots share one frequency axis)            │ (300 px,      │
│ collapsible)  │                                                             │ collapsible)  │
│               │                                                             │               │
├───────────────┴─────────────────────────────────────────────────────────────┴───────────────┤
│ Status bar (28 px): input meters · sample rate & buffer · CPU · delay · test signal state   │
└─────────────────────────────────────────────────────────────────────────────────────────────┘
```

* Default window size: 1280 × 800. Minimum: 960 × 540, which is a 1920 × 1080 screen at 200% scaling. The window comes back at the next start with its size, position, and maximized or full-screen state.
* Below 1280 px of width the Inspector starts collapsed. Its toggle button in the toolbar opens it as an overlay on the right. Below 1100 px the Traces panel does the same on the left. The toggles stay visible at every size (D1).
* Panels can be resized by dragging their inner edge, and collapsed with View ▸ Traces panel (Ctrl+Alt+1) or View ▸ Inspector (Ctrl+Alt+2).
* Keyboard regions, in Tab order: toolbar → Traces panel → plot stack → Inspector → status bar. F6 and Shift+F6 jump between regions (§17.1).

---

## 3. Start-up

* **First launch** opens the Setup assistant over an empty workspace (§6).
* **Later launches** reopen the last session, with its traces and layout, measurements stopped and the test signal off. A banner reads: "Press Start (Space) to measure with *Preset name*." The same input settings are used if the device is present. If the device is missing: "*Focusrite USB* is not connected. Connect it, or pick another interface." with [Choose interface…].
* **After a crash** (the autosave marker is still present): a dialog asks "RigTune closed unexpectedly. Restore the session from 21:14?" with [Restore] and [Start fresh]. This replaces OSM's silent reload.
* **Time to a ready Setup assistant: under 3 s** (quality bar). The assistant opens immediately. The device list fills in as devices are found; slow enumeration shows "Looking for audio interfaces…" in the list.

---

## 4. Menus

The menu bar is the complete list of commands. The toolbar and panels repeat the common ones. The command palette (§11) searches all of them.

| Menu | Items (shortcut) |
|---|---|
| File | New session (Ctrl+N) · Open… (Ctrl+O) · Open recent ▸ (… · Clear list) · Save (Ctrl+S) · Save as… (Ctrl+Shift+S) · Import… (Ctrl+I) · Export ▸ (Snapshot… · Session as OSM 1.5 file… · Plot image…) · Quit (Ctrl+Q) |
| Edit | Undo (Ctrl+Z) · Redo (Ctrl+Shift+Z; also Ctrl+Y on Windows) · Rename (F2) · Duplicate (Ctrl+D) · Delete (Delete) · Select all traces (Ctrl+A, when the Traces panel has focus) · Preferences… (Ctrl+,; on macOS in the application menu) |
| Measure | Start / Stop (Space) · New measurement (Ctrl+Shift+N) · Store snapshot (S) · Store all live measurements (Shift+S) · Reset averages (R) · Find delay (D) · Average selected traces · Compare selected traces (C) · Calibrate SPL… · Setup assistant… |
| Signal | Play / Stop (G) · signal types (radio items) · Signal settings… |
| View | Layouts ▸ (Transfer function Ctrl+1 · RTA + SPL Ctrl+2 · Impulse Ctrl+3 · Spectrogram Ctrl+4 · Custom Ctrl+5) · Save layout as preset… · Show hidden traces (Shift+H) · Traces panel (Ctrl+Alt+1) · Inspector (Ctrl+Alt+2) · Reset view (Ctrl+0) · Theme ▸ (Dark · Light · Follow system) |
| Help | Keyboard shortcuts (F1 or ?) · Wavelength calculator · Show log folder · About RigTune |

"Ctrl" means Cmd on macOS throughout this document. Qt maps it automatically.

---

## 5. Main workspace

### 5.0 Full wireframe (Transfer function layout, measuring, test signal playing)

```
┌──────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────┐
│ [■ Stop] ● Measuring │▌● PINK NOISE PLAYING −18 dBFS ━━●━ [■ STOP SIGNAL]▐│ [Transfer function ▾]                        │
│                                                    [◧ Store snapshot] [⚙ Setup] [⌕ Search Ctrl+K] [◨]                    │
├──────────────────────────┬──────────────────────────────────────────────────────────────────┬────────────────────────────┤
│ TRACES       [+ New ▾]   │ Smoothing [1/12 oct ▾]          [Export image] [⋯ Plots]         │ ● Main L          live     │
│                          │ ┌ Magnitude [⋯] ─────────────────────────────────────────────┐   │ ────────────────────────── │
│ LIVE                     │ │ +12┤                                    ┌───────────────┐  │   │ Inputs                     │
│ ⋮⋮ ● Main L   ✓ Good ◉ ⋯ │ │    ┤   ╭─╮        ╭──╮                  │ 1.25 kHz      │  │   │  Interface [Scarlett ▾]    │
│ ⋮⋮ ● Main R   ✓ Good ◉ ⋯ │ │   0┼───╯ ╰────────╯  ╰─────╮            │ 0.80 ms·27 cm │  │   │  Mic       [In 1 ▾] ▮▮▮▯   │
│ ⋮⋮ ● Sub      ! Fair ◉ ⋯ │ │    ┤                       ╰──          │ ● Main L      │  │   │  Reference [In 2 ▾] ▮▮▮▮   │
│                          │ │ −12┤                                    │  +2.1 dB −34° │  │   │                            │
│ SNAPSHOTS  [Show hidden] │ ├ Phase [⋯] ──────────────────────────────│  98%          │──┤   │ Resolution                 │
│ ⋮⋮ ● Main L 21:14 ✓  ◉ ⋯ │ │+180┤ ─╮    ╭───╮                        │ ● Main R      │  │   │  ( ) Fast                  │
│ ⋮⋮ ● Before EQ    ✓  ◉ ⋯ │ │   0┼  ╰────╯   ╰─────╮                  │  +1.7 dB −41° │  │   │  (•) Balanced              │
│                          │ │−180┤                 ╰─────             │  97%          │  │   │  ( ) Detailed              │
│                          │ ├ Coherence [⋯] ──────────────────────────└───────────────┘──┤   │  16384-point FFT ·         │
│                          │ │100%┤▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔                   │   │  2.9 Hz bins · 341 ms      │
│                          │ │ 70%┤- - - - - - - - - - - - - - - - - -                    │   │ Averaging [Long ▾]         │
│                          │ │   0┤                                                       │   │ Smoothing [1/12 oct ▾]     │
│                          │ └────┴──────┬───────┬────────┬────────┬───────┬─────────────┘    │ Delay 12.35 ms (4.24 m)    │
│ 2 selected               │      20    100     1k     10k      20k  Hz                       │       [Find delay  D]      │
│ [Average] [Compare] [Del]│                                                                  │ ▸ Advanced                 │
├──────────────────────────┴──────────────────────────────────────────────────────────────────┴────────────────────────────┤
│ In 1 ▮▮▮▮▯ −23  In 2 ▮▮▮▮▮ −9 │ 48 kHz · 256 samples │ CPU 11% │ Delay 12.35 ms │ ● Pink noise −18 dBFS                  │
└──────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────┘
```

(The toolbar is drawn on two lines only to fit the page; in the app it is one 48 px row. Real proportions follow §2. The readout box is the crosshair readout, §5.5.)

### 5.1 Toolbar

Left to right:

1. **Start/Stop measuring.** A primary button: "▶ Start" when stopped and "■ Stop" when measuring, with the text "Measuring" and a pulsing dot beside it. Space toggles it, unless a text field has focus. It starts and stops every live measurement that is not individually paused.
2. **Test signal group.**
   * **Stopped:** `Test signal [Pink noise ▾]  −40 dBFS ━●━━━━  [▶ Play]`.
   * **Playing:** the whole group becomes a high-attention bar on an amber background (`warning` colour §9, with dark text). It shows an icon, the words "PINK NOISE PLAYING" (the signal's name), the level, the slider, and a large "■ STOP SIGNAL" button at least 120 × 36 px. Colour is never the only cue: the words change too.
   * **Signal types:** the drop-down lists Pink noise, White noise, Sine, Sine sweep, then a "More signals" section with Brown noise, Burst, MLS, Sine burst and Music-Noise. Music-Noise appears only if its licence is confirmed (PARITY.md §4). Per-signal settings (sine frequency with Octave down and Octave up, sweep range and duration, output channels, even-channel polarity) are under `[⋯]` next to the drop-down, as a popover. Frequencies run from 1 Hz to 24 kHz; an octave step that would leave that range is disabled, as in OSM (D73).
   * **Level:** a slider from −60 to 0 dBFS in 1 dB steps, plus a typed value. The first-ever start level is −40 dBFS. After that, the last level used is remembered. The level is a ceiling for the signal's peaks, as OSM defines it (D43).
   * **Fade-in:** Play fades in from −60 dBFS to the set level in 1 dB steps every 50 ms. The app does this by stepping the generator gain, so the engine does not change (D2). Stop is immediate. When the fade-in ends, the transfer functions' averages restart (D63).
   * G toggles Play/Stop. The status bar repeats the state.
3. **Layout picker.** `Layout [Transfer function ▾]` with the five layouts (§5.2). Ctrl+1–5.
4. **Store snapshot.** Stores the selected live measurement(s), or every live measurement if none is selected. S stores; Shift+S stores all. After storing, the button briefly shows "Stored 'Main L 21:14'", the new row is highlighted, and Undo is offered.
5. **Setup.** Opens the Setup assistant (§6) with the current settings filled in.
6. **Search** `[⌕ Search  Ctrl+K]`. Opens the command palette (§11).
7. **Panel toggles** for the Traces panel and the Inspector (icons with tooltips and accessible names).

Undo and Redo are not on the toolbar. They are in the Edit menu, the command palette and on the keyboard (D3).

### 5.2 Plot stack and layouts

The plot stack shows 1 to 4 plots, stacked vertically. Plots with a frequency axis share it: zooming or panning one zooms or pans them all, and only the bottom plot draws the axis labels. Plots with a time axis (impulse, step response, level over time) each have their own axis. Dividers between plots can be dragged; double-clicking a divider restores the layout's proportions.

| Layout (shortcut) | Plots, top to bottom (height share) | Default trace data |
|---|---|---|
| **Transfer function** (Ctrl+1), default | Magnitude (45%), Phase (35%), Coherence (20%) | All visible traces |
| **RTA + SPL** (Ctrl+2) | RTA (60%), then the SPL panel (40%): big-number tiles over a level-over-time strip (§7) | All visible live measurements and snapshots on the RTA; SPL numbers from the selected live measurement |
| **Impulse** (Ctrl+3) | Impulse response (100%) | All visible traces |
| **Spectrogram** (Ctrl+4) | Spectrogram (70%), RTA (30%), sharing the frequency axis | The spectrogram shows the selected live measurement; the RTA shows all visible traces |
| **Custom** (Ctrl+5) | Up to 4 plots, picked from: Magnitude, Phase, Coherence, RTA, Group delay, Impulse, Step response, Level over time, Spectrogram | As above |

* Every plot has a header with its name and a visible `[⋯]` settings button. This replaces the old per-chart properties panel. Plot settings include: axis range ("Set range…" with exact numbers: the frequency or time range and the plot's own Y range; the frequency range is the whole stack's, as zoom is), phase range (±180° or 0–360°) and rotation (−180° to 180° in 15° steps), coherence display (normal, squared, SNR) and threshold (70 % by default: where magnitude and phase fade, and the coherence plot's dashed line), "Fade low-coherence data" (on by default for magnitude and phase, as in OSM), RTA style (line, bars), RTA scale (dBFS or SPL), peak hold, impulse Y scale (linear or log) and normalise, the spectrogram's colours (the levels at the bottom and top of its colour bar, −90 to 10 dB by default, at least 10 dB apart) and Pause, the level plot's weighting and time (A, C or Z; Slow or Fast), RMS or peak, and Pause, magnitude linear mode, invert Y, and "Show values table" (§17.4). A paused spectrogram or level plot says so in its title. Layout presets keep every setting but Pause (D74).
* `[⋯ Plots]` in the stack header is where the Custom layout is edited: a list of plot types with checkboxes and up/down buttons. Picking any layout and then changing plots turns it into Custom (D4).
* **Coherence** is shown in percent (0–100%) with a dashed threshold line at 70%, OSM's default threshold. Display scaling only; the value is the same as OSM's "normal" coherence.
* **Spectrogram** shows one trace at a time: the selected live measurement. With none selected it shows the empty state (§5.9). Its colour map is §9.5.
* A plot that would show nothing for the current traces says why, inside the plot. For example, an Impulse plot with only RTA measurements reads: "Impulse needs a reference input. Set one in the Inspector."

### 5.3 Smoothing

* There is one smoothing control, at the top left of the plot stack: `Smoothing [1/12 oct ▾]`. The choices are Off, 1/3, 1/6, 1/12, 1/24 and 1/48 octave; 1/12 is the default, as in OSM. It applies to every frequency plot in the stack.
* The Inspector's Basic section repeats the same control (the same setting, not a second one), so it can be changed without moving the mouse back to the plots.
* In the engine this is OSM's "points per octave" setting, with the same banding math: 1/N octave means N points per octave, and Off means raw FFT bins. OSM had one setting per chart; v1 has one per plot stack (PARITY.md §5).
* Smoothing is part of a layout preset and of an analysis preset (§13).

### 5.4 Resolution

The Inspector's Basic section offers `Resolution  ( ) Fast  (•) Balanced  ( ) Detailed`, and shows what that means below:

| Choice | FFT size | At 48 kHz: bin width · window length | At 96 kHz |
|---|---|---|---|
| Fast | 8192 | 5.9 Hz · 171 ms | 11.7 Hz · 85 ms |
| **Balanced** (default, OSM's default) | 16384 | 2.9 Hz · 341 ms | 5.9 Hz · 171 ms |
| Detailed | 32768 | 1.5 Hz · 683 ms | 2.9 Hz · 341 ms |

* The line under the choices always shows the real numbers for the current sample rate, for example "16384-point FFT · 2.9 Hz bins · 341 ms window".
* The FFT size is fixed per choice. It does not change with sample rate (D5); the line under the choices makes the effect of a higher sample rate visible.
* Advanced ▸ "FFT size" offers every OSM mode: 1024 to 65536, and the log time window (LTW). When the exact size is not one of the three above, Basic shows "(•) Custom: 4096-point FFT" or "(•) Custom: log time window".
* Tooltip: "Higher resolution shows more detail in the low frequencies, but reacts more slowly and uses more processor time."

### 5.5 Crosshair, zoom and pan

* **Crosshair.** Moving the pointer over any plot draws a vertical line through every frequency plot at the same frequency.
* **Readout box**, pinned to the top-right corner of the plot stack. It moves to the top-left while the pointer is in the right third, so it never covers the cursor (D6). It shows:
  * the frequency, its period and its wavelength (343 m/s, metres or feet per Preferences);
  * one row per visible trace: colour swatch, name, and that trace's value in every visible plot type (magnitude dB, phase °, coherence %, RTA level).
  * The values use tabular figures, so they do not jitter as they change.
* **Pinning.** A click pins the crosshair at that frequency (a small marker on the axis), so the values stay readable while adjusting something else. Click again, or press Esc, to unpin.
* **Keyboard.** With a plot focused, ←/→ moves the crosshair by 1/48 octave (Shift: 1/6 octave), and Enter pins it.
* **Zoom.** The scroll wheel zooms the shared frequency axis around the pointer. Shift+wheel zooms the Y axis of the plot under the pointer. A trackpad or touchscreen pinch zooms the frequency axis. The + and − keys zoom around the crosshair.
* **Pan.** Drag to pan. Two-finger scroll on a trackpad pans horizontally.
* **Reset.** Double-click a plot to reset its Y axis and the shared frequency axis; the crosshair stays pinned or not, where it was (the double-click's first click does not pin it). Ctrl+0 resets every plot.
* Each plot type has its own default range, as in OSM. The frequency axis runs from 20 Hz to 20 kHz.

### 5.6 Traces panel

```
┌ TRACES ─────────────── [+ New ▾] ┐
│ LIVE                             │
│ ⋮⋮ ● Main L      ✓ Good 97%  ◉ ⋯ │   ← selected row: accent background, delete button shown
│ ⋮⋮ ● Main R      ✓ Good 95%  ◉ ⋯ │
│ ⋮⋮ ● Sub         ! Fair 81%  ◉ ⋯ │
│ ⋮⋮ ● Mic only    RTA         ◉ ⋯ │   ← measurement without a reference: no badge
│                                  │
│ SNAPSHOTS          [Show hidden] │
│ ⋮⋮ ● Main L 21:14 ✓ Good 96% ◉ ⋯ │
│ ⋮⋮ ○ Before EQ   (hidden)    ◌ ⋯ │   ← hidden trace, shown only with "Show hidden"
│                                  │
│ ─────────────────────────────────│
│ 2 selected                       │
│ [Average] [Compare] [Hide] [Del] │
└──────────────────────────────────┘
```

* **Two sections.** LIVE (measurements, and traces computed from live data such as averages) on top, SNAPSHOTS below. A trace's section follows its kind; it cannot be dragged between sections.
* **Row contents:** a drag handle `⋮⋮`, a colour swatch (click for the palette popover §9.3), the name, a quality badge, a show/hide eye, and a `⋯` menu.
  * **Name:** double-click or F2 to edit in place.
  * **Quality badge** for transfer-function traces: the average coherence, in words with an icon and a number:
    * ✓ Good: 90% and above;
    * ! Fair: 70% to 90%;
    * ✕ Poor: below 70%.
    * The number is the mean of the trace's coherence at 1/3-octave band centres from 100 Hz to 10 kHz. It is a new display summary computed in `engine/analysis` with its own tests; it does not change any measurement value (D7).
    * Measurements without a reference show "RTA" instead.
    * Tooltip: "How much of the mic signal is explained by the reference. Low values mean noise, reflections or a wrong delay."
  * **The `⋯` menu:** Rename, Duplicate, Store snapshot (live only), Pause / Resume (live only), Find delay (live only), Export… (snapshots), Delete. Right-click opens the same menu.
* **Selection.** Click selects one trace; Ctrl+click adds to the selection; Shift+click selects a range; ↑/↓ move the selection; Ctrl+A selects all in the panel. The selected trace drives the Inspector. In plots it is drawn 3 px wide (others 2 px) and on top.
* **Hover highlight.** Hovering a row, or a trace in a plot (the pointer within 6 px above or below its line), dims the other traces to 35% opacity, so one line can be found among many (D72).
* **Multi-select action bar.** With two or more traces selected, a bar appears at the bottom of the panel:
  * **Average** creates an Average trace (OSM's Union "Average") in LIVE if any input is live, otherwise in SNAPSHOTS.
  * **Compare** opens Compare (§8) with the first two selected traces.
  * **Hide/Show**, and **Delete** (undoable).
* **Delete:** the trash button (`[Del]` in the wireframes; Lucide trash-2) on the selected row, the Delete or Backspace key, or the `⋯` menu. Deleting a live measurement that a computed trace depends on asks first: "Average 1 uses Main L. Delete both?".
* **Reorder:** drag by the handle, or Alt+↑/↓. The order is also the drawing order: the top row is drawn last, on top.
* **`[+ New ▾]`:** New measurement (Ctrl+Shift+N), Import file… (Ctrl+I).
* **Groups and other v1.1 trace types** from `.osm` files appear as normal rows. A group's members are shown flat, with the group name as a prefix ("Main ▸ L"); see PARITY.md §2.
* **Show hidden** (Shift+H) shows hidden traces greyed out with a crossed-out eye, so they can be found and shown again.

### 5.7 Inspector

The Inspector shows the selected trace. With several traces selected, it shows the action bar's actions and their names. With none selected, it says "Select a trace to see its settings."

**Header:** colour swatch, name (editable), and kind ("live", "snapshot", "average", …).

**Live measurement, Basic section** (always open):

```
Inputs
  Interface   [Scarlett 2i2 ▾]
  Mic         [In 1 ▾]   ▮▮▮▮▯▯ −23 dBFS
  Reference   [In 2 ▾]   ▮▮▮▮▮▯  −9 dBFS     (options include "No loopback cable (internal reference)" and "None (RTA only)")
  Mic calibration  [Load file…]  [✓] Use   "MyMic-1234.txt"
Resolution  ( ) Fast  (•) Balanced  ( ) Detailed        16384-point FFT · 2.9 Hz bins · 341 ms window
Averaging   [Long ▾]        Off · Short · Medium · Long
Smoothing   [1/12 oct ▾]    (same setting as the plot stack, §5.3)
Delay       12.35 ms  (4.24 m)   [Find delay  D]
Analysis preset  [Default ▾]                 (Default · saved presets · Save as preset… · Apply to all live measurements · Manage presets…)
```

* **Averaging** maps Basic choices to OSM's own settings, so no new averaging math is added (D8):
  * Off = no averaging;
  * Short = low-pass 1 Hz;
  * Medium = low-pass 0.5 Hz;
  * Long = low-pass 0.25 Hz (OSM's default, and the default here).
  * Tooltip: "Longer averaging gives a steadier trace but reacts more slowly to changes. After a change, Short settles in about 1 s, Medium in 2 s and Long in 3 s."
  * Measured in Phase 3: the time for a step to settle to 1 % (D45's measure) is 0.9 s, 1.6 s and 2.7 s through the engine's low-pass filters, plus 0.34 s for the Balanced window to fill; `tst_viewmodels::averagingSettleTimes` checks the rounded figures against the filters.
* **Find delay** (D) reads the measurement's estimated delay (the impulse peak, as in OSM's "apply estimated delay") and applies it. If coherence is too low for a clear peak, it says: "Couldn't find a clear delay. Make sure the test signal is playing and the mic hears it." Distance uses 343 m/s (D9).

**Live measurement, Advanced section** (collapsed by default; the open or closed state is remembered):

```
Window          [Hann ▾]                 (Rectangular, Hann, Hamming, Flat top, Blackman-Harris, HFT223D, Exponential)
FFT size        [16384 ▾]                (1024 … 65536, Log time window)
Averaging type  [Low-pass ▾] [0.25 Hz ▾] (Off · Low-pass 0.25/0.5/1 Hz · Average of last N [8 ▾])
Delay           [ 593 ] samples          (= 12.35 ms)
Polarity        [ ] Invert
Gain            [  0.0 ] dB              (set by Calibrate SPL…)
Reference gain  [  0.0 ] dB              (scales the reference input; OSM's "Offset", D68)
Input filter    [None ▾]                 (None, A-weighting, C-weighting, Notch, Band-pass 100 Hz, Low-pass 200 Hz)
[Reset averages  R]
```

**Snapshot:**
* Basic: Notes (multi-line), Gain (dB), Delay (ms, with distance).
* Advanced: Polarity invert, Flip magnitude, Ignore coherence.
* A read-only "Measured with" block: date and time, resolution, window, averaging.
* [Export…].

**Average and Difference traces:** the list of inputs (read-only in v1) and the operation name.

**v1.1 trace types** (Filter, Equaliser, Windowing, Standard line, Sum, Min, Max, Apply, Remote): name, colour, visibility, and the note "Editing this kind of trace comes in a later version. It is kept unchanged when you save."

**Every control** has a tooltip, also shown on keyboard focus after 700 ms. Its text is the control's `Accessible.description` (§17.2).

### 5.8 Status bar

```
In 1 ▮▮▮▮▯ −23  In 2 ▮▮▮▮▮ CLIP │ 48 kHz · 256 samples │ CPU 11% │ Delay 12.35 ms (4.24 m) │ ● Pink noise −18 dBFS
```

* **Input meters.** One per input channel used by any live measurement: a peak meter bar plus the peak in dBFS, held for 1 s.
  * At or above −0.1 dBFS the meter latches a red "CLIP" label (white text on `#c62828`, an icon, and the word). It stays until clicked or until R resets averages.
  * More than 4 inputs collapse to "In 1–8 ▾", which opens a popover with all meters.
  * Clicking a meter selects the measurement that uses that input.
* **Sample rate and buffer size**, from the audio backend. Buffer size needs the engine addition T25 (ARCHITECTURE.md). Where a backend cannot report it, only the sample rate is shown.
* **CPU:** this process's CPU use, updated once per second.
* **Delay:** the selected measurement's applied delay, in ms and distance.
* **Test signal state:** "● Pink noise −18 dBFS" in amber while playing; "Test signal off" otherwise. Clicking it toggles the signal.

### 5.9 Empty states, banners and tooltips

Every empty area says what to do next and offers the button for it.

| Where | Condition | Text | Button |
|---|---|---|---|
| Plot stack | No traces | "Nothing to show yet. Run Setup to connect your interface, or add a measurement." | [Open Setup] [New measurement] |
| Plot stack | Traces exist, nothing measuring, no snapshots visible | "Press Start (Space) to begin measuring." | [▶ Start] |
| Plot stack | All traces hidden | "All traces are hidden. Show them in the Traces panel." | [Show all] |
| Transfer function plots | Measuring, test signal off, no coherent data | "Waiting for a signal. Start the test signal, or play music through the system: any broadband signal works." | [▶ Play test signal] |
| Spectrogram | No live measurement selected | "Select a live measurement in Traces to see its spectrogram." | — |
| SNAPSHOTS section | Empty | "Snapshots you store (S) appear here. Store one before you change the EQ, to compare later." | [Store snapshot] |
| Inspector | Nothing selected | "Select a trace to see its settings." | — |
| Status bar meters | No inputs in use | "No inputs in use" | — |

The plot stack's messages sit in the middle of the plot area, in the body of the plot there, never over a plot's header row (D83).

**Banners** sit at the top of the plot stack, one at a time, newest first, with an action and a close button:
* device lost: "*Scarlett 2i2* was disconnected. Measuring has stopped." [Reconnect] [Choose interface…];
* SPL not calibrated, in SPL views: "Levels are in dBFS because this measurement isn't calibrated." [Calibrate SPL…];
* restored session: "Restored the session from 21:14.";
* sample rate changed by another app: "The interface switched to 44.1 kHz. Measurements restarted."

Engine errors that OSM showed through `Notifier` become banners with plain-language text.

---

## 6. Setup assistant

A modal sheet over the workspace, 720 × 560, with a step bar on top and the buttons at the bottom. It opens on first launch, from the toolbar's Setup button, and from Measure ▸ Setup assistant….

```
┌ Setup ─────────────────────────────────────────────────────────────────────────────────┐
│  ① Interface ── ② Channels ── ③ Level ── ④ Delay ── ⑤ Save                         [✕] │
│ ────────────────────────────────────────────────────────────────────────────────────── │
│                                                                                        │
│  (step content)                                                                        │
│                                                                                        │
│ ────────────────────────────────────────────────────────────────────────────────────── │
│  [Back]                                                  [Skip this step]   [Next ▸]   │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

* **Step 0, the first launch only**, asks what the user wants to do. A choice made once can be changed later in step ①.
  ```
  What do you want to do?
  ┌────────────────────────────────────┐  ┌────────────────────────────────────┐
  │ Tune a sound system                │  │ Measure level and spectrum only    │
  │ Compare the mic with the signal    │  │ Just a mic: RTA and SPL meters.    │
  │ sent to the speakers (transfer     │  │ No test signal needed.             │
  │ function). Needs an output and a   │  │                                    │
  │ loopback cable, or uses the        │  │                                    │
  │ internal reference.                │  │                                    │
  └────────────────────────────────────┘  └────────────────────────────────────┘
  ```
  "Measure only" skips the reference, the test signal and delay: the steps are ① Interface → ② Mic → ③ Level (no test signal; offers Calibrate SPL) → ⑤ Save.
* **The step bar** is clickable for steps already visited. Esc or ✕ asks "Leave setup? Your choices so far are kept." [Leave] [Stay]. Settings take effect as each step is completed, so leaving early keeps what was done.
* **Test signal safety.** The signal plays only in steps ③ and ④, always starts quiet (§6.3), and the sheet always shows the large "■ STOP SIGNAL" button while it plays. G works here too.

### 6.1 Step ①: Interface and sample rate

```
Which audio interface are you using?

  Use a saved setup  [— none — ▾]            (I/O presets, §13; picking one fills in every step)

  Driver         [ASIO ▾]  [ASIO Compatible logo]   (Windows only: WASAPI · ASIO®, if built with ASIO)
  Interface      [Scarlett 2i2 USB ▾]         2 inputs · 2 outputs
  Test signal to [Same interface ▾]           (or another output device)
  Sample rate    [48 kHz ▾]                   (the rates the device reports)
  Buffer size    256 samples (5.3 ms)          Change it in the interface's own control panel.  [Open control panel]   (ASIO only)

  ⓘ 48 kHz is a good choice for live sound. Higher rates use more processor time.
```

* The list fills in as devices are found and updates when a device is plugged in or removed.
* **ASIO logo.** In builds with ASIO, the official ASIO Compatible logo sits next to the Driver choice. It uses the white artwork on the dark theme and the black-and-white artwork on the light theme, unaltered and at least 48 px tall. The Usage Guidelines ask for the logo in every dialog that enables or configures ASIO when the user turns it on manually (ARCHITECTURE.md §8).
* Only devices with at least one input are listed for "Interface". "Measure only" does not ask for an output.
* "Test signal to" starts at Same interface. Opened again on a live measurement, Setup shows the output that measurement's setup chose (D84).
* Sample-rate selection and buffer-size reporting need T25 (ARCHITECTURE.md). If a backend cannot set the rate (for example WASAPI in shared mode), the row shows the current rate read-only, with: "Windows sets this rate. Change it in Sound settings, or use ASIO."
* Next is enabled once an interface is chosen.

### 6.2 Step ②: Channels

```
Which input is which?                                     Live levels — tap the mic to see it move
                                                          In 1  ▮▮▮▯▯▯ −41   (•) Mic        ( ) Reference
  ┌─ How to connect ──────────────────────────────────┐   In 2  ▮▮▮▮▮▯ −12   ( ) Mic        (•) Reference
  │                                                   │   In 3  ▯▯▯▯▯▯  −∞   ( ) Mic        ( ) Reference
  │   [Out 1]──┬──────────────▶ mixer / speakers ◀))  │   In 4  ▯▯▯▯▯▯  −∞   ( ) Mic        ( ) Reference
  │            │                                      │
  │            └──(loopback cable)──▶ [In 2] Reference│   Test signal goes to   [✓] Out 1  [ ] Out 2
  │                                                   │
  │   mic ◀))) ─────────────────────▶ [In 1] Mic      │   [ ] No loopback cable (internal reference)
  └───────────────────────────────────────────────────┘       Less accurate: doesn't include the interface's
                                                              own delay. Use a cable when you can.
  Mic calibration file (optional)  [Load file…]
```

* The diagram is drawn from the current choices: the channel numbers in it change as the radio buttons change. With "No loopback cable", the loopback branch is replaced by the note "Internal reference".
* The meters run live as soon as the step opens (InputMonitor, ARCHITECTURE.md). Tapping the mic moves its meter.
* Validation, inline in plain words:
  * Mic and Reference on the same input: "The mic and the reference must be different inputs."
  * No output ticked: "Choose at least one output for the test signal."
* More than 8 inputs: the meter list scrolls, and a filter field "Show inputs…" appears.

### 6.3 Step ③: Level check

```
Let's check the levels.                                            [ ■ STOP SIGNAL ]

  Test signal  Pink noise   −40 dBFS  ━━●━━━━━━━  [Quieter −3 dB] [Louder +3 dB]

  Mic         In 1  ▮▮▮▮▯▯▯▯▯▯  −32 dBFS      ✓ Good — 24 dB above the room noise
  Reference   In 2  ▮▮▮▮▮▮▯▯▯▯  −18 dBFS      ✓ Good

  Room noise (measured before the signal started): −56 dBFS
```

The sequence:
1. For 2 s the mic's level is recorded with the signal off; this is the "room noise". The screen says "Listening to the room… keep it quiet for 2 seconds."
2. The test signal then fades in from −60 to −40 dBFS (D2).
3. The user raises the level with the slider or the Louder/Quieter buttons until both rows show Good. Next is always enabled: the user may continue with warnings showing.

Messages, checked continuously, first match per row. The thresholds live in one place in the app (`SetupThresholds`), so they can be tuned in Phase 3 testing:

| Row | Condition | Message |
|---|---|---|
| Either | Peak ≥ −0.1 dBFS (latched) | ✕ "Clipping. Turn down the input gain on your interface." |
| Reference | Peak < −60 dBFS | ✕ "No signal on the reference input. Check the loopback cable from Out 1 to In 2." |
| Reference | Peak > −3 dBFS | ! "The reference is very hot. Turn down its input gain a little." |
| Mic | Less than 3 dB above the room noise | ✕ "The mic doesn't hear the test signal. Is the amp on? Is the mic plugged into In 1, with phantom power if it needs it?" |
| Mic | 3–10 dB above the room noise | ! "Too quiet. Turn up the test signal or the amp, or move the mic closer." |
| Mic | 10–20 dB above the room noise | ! "Usable, but louder gives cleaner results." |
| Mic | 20 dB or more above the room noise, and peak < −3 dBFS | ✓ "Good — 24 dB above the room noise." |
| Reference | Otherwise | ✓ "Good" |

"Above the room noise" compares the RMS level with the signal on to the room-noise RMS level, both Z-weighted and Slow. This uses the existing meters; there is no new math.

In "Measure only" mode, this step shows the mic meter and the room level, and offers [Calibrate SPL…] (§16.2).

### 6.4 Step ④: Delay

```
Finding the delay between the reference and the mic…

  ┌ Impulse ────────────────────────────────────────────┐
  │            │                                        │
  │            │▲ peak                                  │
  │ ───────────┘╰─────────────────────────────────────  │
  │ 0          12.35 ms                         50 ms   │
  └─────────────────────────────────────────────────────┘

  Delay   12.35 ms   ≈ 4.24 m (13.9 ft) from the speaker       ✓ Clear peak

  [Find again]                       The delay is applied to the measurement automatically.
```

* The step runs the measurement and reads its estimated delay, the same value as D in the workspace. It shows a small impulse plot with the peak marked, the delay in ms, and the distance at 343 m/s (D9) in the user's units, plus the other unit in brackets.
* "Clear peak" means coherence above 70% over 100 Hz–10 kHz (the quality badge, D7).
* Otherwise: "! Couldn't find a clear peak. Turn the test signal up, or check that the mic is in front of the speaker." [Find again].
* Skipping leaves the delay at 0.

### 6.5 Step ⑤: Save as preset

```
Save these settings so you can use them again.

  Preset name   [ FOH — Scarlett 2i2               ]
  Includes      Interface, sample rate, mic and reference inputs, test-signal outputs,
                mic calibration file, delay

  [✓] Use this preset when RigTune starts

  [Finish]
```

* Saves an I/O preset (§13). The name is pre-filled as "*Interface name*", or "*Interface* (2)" if that name is taken.
* **Finish** closes the assistant and opens the workspace in the Transfer function layout (RTA + SPL for "Measure only"), with the measurement running. If the test signal was playing in step ④ it keeps playing, because the next thing to look at is the transfer function. The toolbar shows the playing state and the Stop button.

---

## 7. SPL view

The SPL panel appears in the RTA + SPL layout and can be added to Custom.

```
┌ RTA ────────────────────────────────────────────────────────────────────────── [⋯] ┐
│  (RTA plot)                                                                        │
├ SPL — Main L ──────────────────────────────────────── [Calibrate SPL…] [Reset] [⋯] ┤
│ ┌─────────────────┐ ┌─────────────────┐ ┌─────────────────┐ ┌─────────────────┐    │
│ │ LAeq 10 min     │ │ LA Fast         │ │LCpeak Fast (max)│ │ LCeq 10 min     │    │
│ │                 │ │                 │ │                 │ │                 │    │
│ │  96.4 dB SPL    │ │  98.1 dB SPL    │ │ 121.7 dB SPL    │ │ 104.2 dB SPL    │    │
│ │ ! Over limit    │ │                 │ │                 │ │                 │    │
│ └─────────────────┘ └─────────────────┘ └─────────────────┘ └─────────────────┘    │
│ ┌ Level over time (LA Slow) ─────────────────────────────────────────────────────┐ │
│ │ 100 ┤        ╭╮   ╭──╮                                                         │ │
│ │  90 ┤ ───────╯╰───╯  ╰────────                                                 │ │
│ │     └────────────────────────────── 10 min ────────────────── now              │ │
│ └────────────────────────────────────────────────────────────────────────────────┘ │
└────────────────────────────────────────────────────────────────────────────────────┘
```

* **Tiles.** 1 to 8 tiles, 4 by default; the panel's `[⋯]` sets the count.
  * Numbers are 72 px at 100% scale, with tabular figures. The label above each number is 15 px.
  * The default tiles are LAeq 10 min, LA Fast, LCpeak (maximum since reset) and LCeq 10 min.
  * Clicking a tile opens a popover to change what it shows. The choices are exactly OSM's meter types: RMS level, Peak, Crest factor, THD+N, Leq (1, 5, 10, 15, 30, 60, 120 min), Gain, Delay and Time; weighting A, B, C or Z; and time Fast or Slow.
  * "Maximum since reset" (peak hold) is available for RMS level, Peak, Crest factor, Leq and Gain (D25); its tile's name ends in "(max)".
  * Numbers are written as OSM's meters wrote them: one decimal, the clock to the minute. THD+N reads in percent, with two decimals below 1 % (OSM's "‰" there was 100 times the value: U21; open question 21 settled on percent).
  * The tiles, their count and their limits are a preference, kept between sessions (D68).
  * Fast and Slow are labelled "Fast (125 ms average)" and "Slow (1 s average)", because OSM's meters use rectangular averaging windows, not IEC 61672 exponential time weighting (ARCHITECTURE.md notes). The label must not imply a sound level meter class.
* **Limit (optional, per tile).** When a level is above its limit, the tile shows an icon, the words "Over limit" and an amber border. This is OSM's "threshold".
* **Source.** The panel follows the current trace when it is a live measurement, else the first live measurement (D68). Its header names it ("SPL — Main L"). Snapshots cannot be the source: they hold no level data. With no live measurement the tiles show "—" and the panel offers [New measurement].
* **Uncalibrated.** Until the measurement is calibrated (its gain is not 0 dB, D68), the numbers read in dBFS ("−23.6 dBFS") and the banner from §5.9 shows: "Levels are in dBFS because this measurement isn't calibrated. [Calibrate SPL…]". Nothing is labelled "dB SPL" until it is calibrated.
* **Reset** clears Leq integration and peak holds (R does the same, together with averages). A change of the measurement's gain, Calibrate SPL included, does it too (D68).
* **Level over time.** A strip under the tiles, showing one chosen metric (LA, LC or LZ, Slow or Fast; default LA Slow) over the last 1, 5 or 10 minutes (default 10). This is OSM's "Level" chart. Its unit follows the tiles' (dB SPL or dBFS). The panel's `[⋯]` chooses the tile count, the metric and the span, and pauses the strip.

---

## 8. Compare

Compare is a mode of the workspace, not a separate screen.

* **Entering:** with exactly two traces selected, click Compare (action bar), press C, or choose Measure ▸ Compare selected traces. With fewer than two selected, Compare asks for them in its bar.
* **Which trace is A.** A is the "after" trace and B the "before" trace. When one of the two is live, it becomes A. When both are snapshots, or both live, the newer one becomes A, by the order they were made (D66). [⇄ Swap] exchanges them, and choosing B's trace as A swaps them too.
* **The compare bar** sits above the plot stack:

```
┌ Compare ─────────────────────────────────────────────────────────────────────────────────────────────┐
│ A (after) [Main L — live ▾]   B (before) [Main L 21:14 ▾]   [⇄ Swap]   Show: [Both | Before | After] │
│ [✓] Show difference A − B                                                              [Done  Esc]   │
└──────────────────────────────────────────────────────────────────────────────────────────────────────┘
```

* **Overlay.** Both traces are drawn as usual. Every other trace is dimmed to 35% (not hidden), so context remains.
* **Before/after toggle.** "Both | Before | After" is a segmented control; B cycles through it. "Before" shows only B and "After" only A, at full strength, for flicking between the two while listening or adjusting.
* **Difference trace.** When on, a "Difference A − B" plot is inserted directly below Magnitude. It shows A − B in dB, centred on 0 dB, so a positive value means "A is louder here". If Phase is visible, a "Phase difference A − B" plot is inserted directly below Phase: the phase of A relative to B (D76). A separate plot keeps one Y axis per plot.
  * It takes a quarter of the plot stack's height, and the other plots share the rest in their usual proportions; with the phase difference, the two take a fifth each. Its range is ±12 dB until zoomed. No layout offers them: they come and go with Compare.
  * The crosshair readout (§5.5) adds a last row for it: its magnitude, and its phase while the phase difference is shown.
  * The difference trace is drawn in the `textPrimary` colour, so it cannot be mistaken for a measurement.
  * It updates live when A or B is live.
  * It is the engine's Union trace, Subtract in the dB type: `tst_union` shows it equals magnitude A (dB) − magnitude B (dB) at every bin, within 10⁻⁵ dB (Diff gives the absolute value, so it loses which trace is louder).
* **More than two snapshots** can be overlaid by simply showing them. Compare's difference is always between exactly two.
* **Leaving:** Done or Esc restores the dimmed traces. Esc first closes anything nearer, as §17.1 says: a rename, a pinned crosshair, a popover (D66). "Keep difference as a trace" in the bar's `⋯` keeps it in the Traces panel as "Difference N", an undoable step (§14).

---

## 9. Colour and themes

### 9.1 Themes

* **Dark** is the default. **Light** and **Follow system** are under View ▸ Theme and in Preferences.
* The Qt Quick Controls style is **Fusion**, driven by an application palette (D10). Fusion follows `QPalette`, so both themes come from one set of tokens, and it has desktop density and visible focus frames. The app selects it through its own style, `App.Style`: Fusion with the outlines of five controls drawn in `fieldOutline` (D71).
* Custom components (toolbar groups, trace rows, tiles, plots) read the same tokens from a `Theme` singleton.

| Token | Dark | Light | Contrast (checked with WCAG formula) |
|---|---|---|---|
| `window` (app background) | `#121212` | `#f3f3f3` | — |
| `panel` (Traces, Inspector, bars) | `#222222` | `#f3f3f3` | — |
| `chartSurface` | `#191919` | `#ffffff` | — |
| `field` (text fields, menus; Fusion's `base`) | `#2a2a2a` | `#ffffff` | Check and radio boxes are filled with it; their outline is `fieldOutline` (D60, D71) |
| `fieldOutline` (text fields, spin boxes, check and radio boxes) | `#707070` | `#8a8a8a` | 3.2:1 on dark panel, 3.8:1 on dark window · 3.1:1 on light panel and window, 3.5:1 on white (≥ 3:1 for graphics, D71) |
| `textPrimary` | `#efefef` | `#191919` | 15.3:1 on dark chart, 13.8:1 on dark panel · 17.6:1 on white |
| `textSecondary` (axis labels, hints) | `#a6a6a6` | `#5e5e5e` | 7.2:1 / 6.5:1 dark · 6.5:1 / 5.8:1 light (AA ≥ 4.5:1) |
| `grid` (decorative) | `#3a3a3a` | `#e3e3e3` | 1.6:1 / 1.3:1, recessive on purpose; labels carry the values |
| `axis` (axis lines, plot frames) | `#707070` | `#8a8a8a` | 3.6:1 · 3.5:1 (≥ 3:1 for graphics) |
| `accent` (selection, focus ring, primary buttons) | `#6aabf1` | `#1b64be` | 7.3:1 / 6.6:1 dark · 5.8:1 / 5.2:1 light |
| `warning` (signal playing, over limit) | `#fbb315` background, `#191919` text | `#fbb315` background, `#191919` text; `#a35f00` for warning text (`warningText`) | 9.7:1 · 5.0:1 on white, 4.51:1 on the light panel: just over 4.5:1, so the light panel must not get darker |
| `critical` (clip, errors) | `#dc3c3d`; CLIP label white on `#c62828` | `#b3261e`; CLIP label white on `#c62828` | 4.0:1 graphic · 5.6:1 label · 6.5:1 text |
| `criticalText` (error messages) | `#f06b6b` | `#b3261e` | 5.3:1 on dark panel, 5.9:1 on dark chart · 5.9:1 on light panel, 6.5:1 on white (D71) |
| `good` (quality badge, "Good") | `#0aac23` | `#006c10` | 5.8:1 · 6.7:1 |

Status colours always come with an icon and a word; colour is never the only signal (§17).

`cmake/check_contrast.py`, run by CTest, checks each pair in this table and the trace colours of §9.2 against its minimum, reading `Theme.qml`, the palette in `Main.qml` and the two literal colours (the signal group's text, the CLIP label), so a colour change that breaks a pair fails the tests.

### 9.2 Trace palette

Trace colours are assigned in this fixed order. They come from a published, CVD-validated categorical palette, the default instance of the data-visualisation method used for this design. The dark column is the same hues stepped for the dark surface.

| Slot | Hue | Dark theme | Light theme |
|---|---|---|---|
| 1 | blue | `#338ced` | `#257de0` |
| 2 | orange | `#e76624` | `#f47230` |
| 3 | aqua | `#00a888` | `#00b894` |
| 4 | yellow | `#d28e05` | `#f2a600` |
| 5 | magenta | `#e24d8b` | `#ee7fac` |
| 6 | green | `#0aac23` | `#008a17` |
| 7 | violet | `#9887ef` | `#6a4ce2` |
| 8 | red | `#eb6263` | `#ec4647` |

Validation results (checked with the validator script on #191919 and #ffffff, December 2026):

* **Neighbouring slots** pass every check in both themes:
  * worst colour-vision-deficiency separation ΔE 10.1 dark and 11.8 light (target ≥ 8);
  * normal-vision separation ≥ 20.5 (floor 15).
* **Any two of the first three slots** (blue, orange, aqua) stay distinguishable under protan and deutan simulation, in both themes: worst ΔE 12.8 dark and 12.6 light, all pairs.
* **Four or more traces on one plot** cannot all be told apart by colour alone. No eight-colour palette can, and slot 4 (yellow) against slot 2 (orange) falls below the floors. So identity never depends on colour alone:
  * names in the Traces panel and in the crosshair readout;
  * hover highlighting that dims every other trace (§5.6);
  * the selected trace drawn wider and on top;
  * the values table (§17.4).
* **Contrast.** Dark theme: all eight are ≥ 3:1 against the chart surface. Light theme: orange, aqua, yellow and magenta are 2.0–2.9:1 against white. The same relief applies (names, readout, table), and traces are never thinner than 2 px.

Assignment rules:
* A new live measurement takes the lowest slot not used by another live measurement.
* A snapshot takes its source's colour, so "before" and "after" of the same measurement look related. Compare and hover separate them, and the user can recolour.
* An imported snapshot has no source: it takes the lowest slot no trace uses, live or not, or the least used one when all eight are (D70).
* Colour follows the trace: hiding or deleting a trace never repaints the others.
* **Colours in files.** Each trace stores its colour in the session file (`.osm` keeps an RGBA colour per source). A trace whose stored colour is one of the slots takes that slot's value for the current theme. Any other colour is kept exactly.

### 9.3 Colour popover

The swatch opens a popover with the 8 slot colours, labelled by hue name for screen readers ("Slot 2, orange"), and [Custom colour…]. Custom colours use the platform colour dialog.

### 9.4 Line styles

* Live and snapshot traces: 2 px solid lines.
* Selected trace: 3 px.
* Coherence fade: the line's alpha follows coherence, as in OSM ("Fade low-coherence data"), with a floor so faded segments stay visible: alpha 0.2 below the threshold, where OSM's was 0 (D33).
* The coherence threshold line: 1 px dashed, `textSecondary`.
* Crosshair: 1 px, `textSecondary`.
* Dash patterns per trace, as a second identity channel for colour-blind users, are a v1.1 item. They need a dashed-line material for the scene-graph renderer (D11).

### 9.5 Spectrogram colour map

* A perceptually uniform sequential map whose lightness rises from dark to bright: matplotlib's "inferno" (CC0) for both themes.
* No rainbow maps.
* A colour bar with dB labels sits at the right edge of the spectrogram.
* The dB range (min/max) is set in the plot's `[⋯]`, as in OSM.

---

## 10. Icons and type

### 10.1 Icons

* **Lucide** (ISC licence) SVG icons, bundled as files and rendered with Qt SVG (D12). They replace `fonts/osm.ttf`, whose licence is unknown (ARCHITECTURE.md §9).
* The alternative, if Lucide lacks something, is Material Symbols (Apache-2.0). Icon sets are not mixed within one toolbar.
* Every icon-only button has a tooltip and an `Accessible.name`.
* Planned icons: play, square (stop), circle (measuring), audio-waveform (test signal), layout-grid, camera (store snapshot), settings, search, panel-left, panel-right, eye, eye-off, grip-vertical, more-horizontal, trash-2, plus, copy, download (export), upload (import), triangle-alert, circle-check, circle-x, info, undo-2, redo-2, arrow-left-right (swap), crosshair, maximize (reset view), sliders-horizontal.

### 10.2 Type

* The platform UI font: San Francisco on macOS, Segoe UI on Windows, the system default on Linux (D13). Roboto is no longer bundled.
* Numeric readouts (readout box, meters, SPL tiles, Inspector values) enable tabular figures with `font.features: { "tnum": 1 }`.

| Use | Size at 100% | Weight |
|---|---|---|
| Body, controls, trace names | 14 px | Regular |
| Section headings (TRACES, Inputs) | 12 px, uppercase, letter-spaced | Semibold |
| Axis labels, hints | 12 px | Regular |
| Status bar numbers | 15 px | Medium |
| Readout box | 14 px | Regular; trace values Medium |
| SPL tile numbers / labels | 72 px / 15 px | Medium / Regular |
| Setup step heading | 20 px | Semibold |

---

## 11. Command palette

* Opened with Ctrl+K or the toolbar's Search. A centred box, 560 px wide, with a search field and a result list.

```
┌──────────────────────────────────────────────────────────────┐
│ ⌕ [ stor                                                   ] │
│ ──────────────────────────────────────────────────────────── │
│ ▸ Store snapshot                                        S    │
│   Store all live measurements                     Shift+S    │
│   Restore session from autosave…                             │
│   Go to trace: "Main L 21:14" (snapshot)                     │
└──────────────────────────────────────────────────────────────┘
```

* **Contents:** every menu command, every layout, every signal type, theme switching, presets ("Load I/O preset: FOH — Scarlett", "Load layout preset: …", "Load analysis preset: …", and the palette-only "Save I/O preset…", "Save analysis preset…" and "Manage presets…"), traces by name ("Go to trace: …", which selects it), tools (Wavelength calculator, Calibrate SPL…, Show log folder), and toggles ("Show hidden traces", "Fade low-coherence data").
* **Matching:** words in any order and initials ("ss" matches Store snapshot). Each row shows its shortcut.
* **Empty query** shows the 5 most recent commands, then all commands grouped by menu.
* **Keys:** ↑/↓ move, Enter runs, Esc closes. Disabled commands are listed greyed out, with the reason ("Find delay — needs a measurement with a reference").
* **Wavelength calculator** (OSM's right-click calculator) is a small dialog opened from the palette or Help. It converts between frequency, period, wavelength and half wavelength, in metres or feet (Preferences' units), at 343 m/s (D9). Typing in any field updates the other three as you type; the field being typed in keeps its text until you leave it. Values show 4 significant digits (D73).

---

## 12. Keyboard shortcuts

* The shortcut sheet opens with F1 or `?`. It is generated from the same action table that registers the shortcuts, so it cannot go out of date.
* It is a searchable two-column list grouped as below. **Export PDF** saves the whole sheet as an A4 PDF, black on white, to print from any PDF viewer (D72).
* Single-letter shortcuts work only when no text field has focus.

| Group | Key | Action |
|---|---|---|
| Measuring | Space | Start / stop measuring |
| | S / Shift+S | Store snapshot / store all live measurements |
| | R | Reset averages, peak holds and Leq |
| | D | Find delay for the selected measurement |
| | Ctrl+Shift+N | New measurement |
| Test signal | G | Play / stop the test signal |
| Traces | ↑ / ↓ | Select previous / next trace |
| | Ctrl+A | Select all traces (Traces panel focused) |
| | F2 | Rename |
| | Ctrl+D | Duplicate |
| | Delete, Backspace | Delete (undoable) |
| | Alt+↑ / Alt+↓ | Move trace up / down |
| | H / Shift+H | Hide or show the selected traces / show hidden traces in the list |
| | C | Compare the two selected traces |
| | B | In Compare: cycle Both / Before / After |
| Plots | Ctrl+1 … Ctrl+5 | Layouts |
| | ← / → (Shift: bigger steps) | Move the crosshair |
| | Enter / Esc | Pin / unpin the crosshair |
| | + / − | Zoom the frequency axis |
| | Ctrl+0 | Reset every plot's view |
| Session | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+I | New, open, save, save as, import |
| | Ctrl+Z / Ctrl+Shift+Z (Ctrl+Y on Windows) | Undo / redo |
| App | Ctrl+K | Command palette |
| | F1, ? | Shortcut sheet |
| | Ctrl+, | Preferences |
| | F6 / Shift+F6 | Next / previous window region |
| | Ctrl+Alt+1 / Ctrl+Alt+2 | Show/hide Traces panel / Inspector |
| | Ctrl+Q | Quit |

* Ctrl+H is not used, because Cmd+H hides the application on macOS. "Show hidden traces" is Shift+H instead. PARITY.md §8 is updated to match.
* Ctrl+D (duplicate) replaces OSM's Ctrl+D (dark mode); Theme is in the View menu and the palette.

---

## 13. Presets

There are three kinds of preset (#139). Each is a JSON file in the app's data folder.

| Kind | Contains | Saved from | Loaded from |
|---|---|---|---|
| **I/O** | One measurement's driver, interface, sample rate, mic and reference inputs, mic calibration file path, gain (SPL calibration), reference gain and delay; the test-signal outputs | Setup step ⑤; "Save I/O preset…" in the command palette (the selected live measurement, or the first) | Setup step ①'s "Use a saved setup [▾]"; command palette; start-up (the preset marked "Use this preset when RigTune starts") |
| **Layout** | Layout, plot list and heights, each plot's ⋯ settings and value or time range, the frequency range, smoothing, SPL tiles | View ▸ Save layout as preset… (also in the palette) | The layout picker lists saved layouts below the five built-in ones; command palette |
| **Analysis** | Resolution (FFT size), window, averaging type and value, smoothing, input filter | Inspector ▸ Analysis preset ▸ Save as preset…; "Save analysis preset…" in the command palette | Inspector ▸ Analysis preset; command palette |

* **Built-in presets:** "Default" for analysis (OSM's defaults: 16384-point FFT, Hann, low-pass 0.25 Hz, no input filter, 1/12 octave) and the five built-in layouts. They cannot be renamed or deleted; Default can be duplicated. A saved preset cannot take a built-in's name, in any letter case.
* **Names:** the name dialog suggests the interface's name (I/O), the layout's (layout) or "Analysis", made unique with " (2)". A name already saved is allowed and replaces that preset, and the dialog says so first ("A preset with this name exists. Saving replaces it."); renaming onto a taken name is refused.
* **Manage presets…** ends the Inspector's Analysis preset menu and the layout picker, and is in the palette. Its tabs (I/O, Layouts, Analysis) list the saved presets only, with Rename…, Duplicate ("Name copy"), Delete… (asked first), Export… and Import… (a `.json` file; an imported name already taken gets " (2)"). The I/O tab has "Use this preset when RigTune starts"; renaming that preset keeps it, deleting it leaves none.
* **The Analysis preset button** shows the preset that the selected live measurement and the smoothing match, or "Custom". The averaging value counts only with FIFO averaging and the low-pass frequency only with low-pass averaging. Of presets with the same values, it shows the one saved or loaded last.
* **Loading an analysis preset** changes the selected live measurement only, as one undo step ("Load analysis preset 'X'"); the smoothing is a view setting, which undo leaves. "Apply to all live measurements", in the same menu, gives the other live measurements the selected one's settings as one step.
* **Loading an I/O preset** sets the selected live measurement, or adds one, as one undo step ("Load I/O preset 'X'"); the sample rate and the test signal's outputs are not undone (§14). An I/O preset whose interface is missing loads everything except the device, then shows the "not connected" banner (§3). At start-up it is not an undo step.
* **Loading a layout preset** is navigation, not an undo step (§14, D14). The layout picker shows its name until the layout or the plot list changes.
* **Damaged presets:** values are checked on loading and importing, as `.osm` files are (D67). A damaged preset does not load and shows the banner "The preset *name* is damaged."; a file that is not a preset is refused with "*file* isn't a preset file, or it is damaged."

---

## 14. Undo and redo

* **Undoable** (one `QUndoStack` per session, in the app layer):
  * adding, deleting, duplicating and reordering traces;
  * renaming, recolouring, show/hide;
  * storing a snapshot (undo removes it);
  * every Inspector change (measurement and snapshot settings, notes);
  * Average and Difference trace creation;
  * importing a file (undo removes the snapshot);
  * Find delay (undo restores the previous delay);
  * loading an I/O or analysis preset, and Apply to all live measurements (loading a layout preset is navigation, §13);
  * SPL calibration.
  * EQ changes join this list in v1.1.
* **Not undoable:** start/stop measuring, the test signal, view state (zoom, pan, crosshair), layout switching, panel sizes, theme. These are navigation, not edits (D14).
* **Merging:** dragging a slider or typing in a field is one step, merged until the control loses focus or 1 s passes. The second runs from the last change, so a long drag stays one step; a step merged back to where it started is dropped (D65).
* **Names:** the Edit menu shows the step name: "Undo Rename 'Main L'", "Redo Delete 2 traces". Steps: Rename 'X', Show/Hide 'X', Hide N traces, Show all traces, Change colour of 'X', Move 'X', Duplicate 'X', Delete 'X' / Delete N traces, Store snapshot of 'X' / Store N snapshots, Add 'X' (a new measurement, average or imported file), Find delay, Load calibration file, Use calibration / Stop using calibration, Calibrate SPL of 'X', Load I/O preset 'X', Load analysis preset 'X', Apply analysis settings to all live measurements, and Change ⟨setting⟩ for the Inspector's fields ("Change delay", "Change averaging").
* **Lifetime:** history is cleared on New session and Open. It does not survive a restart.
* **What a step keeps** (D65): only the values it changed, so undoing it leaves changes made outside the history alone; a deleted trace is kept as itself, not a copy, until history lets its step go. A Find delay that puts the old delay back (§5.7) takes its step with it. The Setup assistant's changes are not a step (D64).

---

## 15. Files

* Open (Ctrl+O): one dialog with the filter "Session files (*.osm *.rigtune)". `.rigtune` is the new format's extension (D77, ARCHITECTURE.md §6).
* Opening an OSM 1.5.x `.osm` file shows the banner "Opened an Open Sound Meter 1.5 file. Saving will use the RigTune format; use File ▸ Export ▸ Session as OSM 1.5 file to keep it compatible." This banner is the one place in the app interface, besides About, where the name Open Sound Meter appears: it names the file format, not this app (D15).
  * The session takes the file's name, but has no file yet: Save asks where, offering the same name in the new format. A name typed with `.osm` is given the new extension, so Save never writes over an OSM file (D67).
  * A group's members are listed in its place, each named with the group first ("Group / Name"); saving, in either format, puts them back in the group (D67).
  * A measurement whose interface is not connected measures with the default one, as in OSM, and shows §3's "not connected" banner.
  * A one-snapshot or equaliser `.osm` file adds its trace to the open session, as in OSM, as an undoable "Add 'Name'" step.
  * A damaged file, or one with values the engine cannot load safely, is refused with "*name* isn't a session file, or it is damaged." and the open session stays.
* Save (Ctrl+S) writes the new format.
* Export ▸ Session as OSM 1.5 file… writes the session as OSM 1.5 writes it, groups included, for OSM users.
* Import (Ctrl+I) opens transfer functions (txt, csv, cal, frd) and impulses (txt, csv, wav) as snapshots, read as OSM 1.5 reads them (D70):
  * The file says what it is. WAV is an impulse. For text, the separator is the one (tab, `;`, `,` or space) that gives the most lines of numbers. A header naming frequency or time decides; otherwise a negative first value means an impulse, and three or more columns, or a first column that is not evenly spaced, a transfer function.
  * Two evenly spaced columns with no header to tell (FFT bins, or a time axis) get the "Which column is which?" step: the first rows, then "Frequency (Hz) and magnitude (dB): a transfer function" (the default) or "Time (ms) and amplitude: an impulse response", and [Import] [Cancel].
  * The snapshot is named after the file, takes a colour slot no trace uses (§9.2), becomes the current trace, and is one undoable "Add 'name'" step.
  * A file the plots can't show is refused with the banner "*name* isn't a transfer function or impulse response file, or it is damaged.", and a WAV file the app can't read with "*name* isn't a WAV file the app can read. It reads PCM of 16, 24 or 32 bits and 32-bit float." The log names the reason.
* Export ▸ Snapshot… (also the snapshot Inspector's [Export…] and a snapshot's `⋯` ▸ Export…) offers the formats the current snapshot has data for: osm always; cal, txt, csv and frd with a frequency response; wav with an impulse response sampled at a rate WAV can hold. The file's own extension wins when it is one of those; otherwise the chosen filter's is added.
* Export ▸ Plot image… (also the plot toolbar's [Export image]) writes a PNG of the plot stack at 2× resolution, with the legend (the shown traces' names and colours) drawn into its top left. A pinned crosshair and its readout are kept, the readout at the top right; the pointer's crosshair is left out.
* Autosave runs every 30 s, as in OSM. Recovery is §3.

---

## 16. Dialogs

### 16.1 About

```
┌ About RigTune ─────────────────────────────────────────┐
│  [app icon]   RigTune                                  │
│               Version 1.0.0 (abc1234) · Qt 6.12.x         │
│                                                           │
│  Based on Open Sound Meter by Pavel Smokotnin             │
│  https://github.com/psmokotnin/osm                        │
│                                                           │
│  Licensed under the GNU General Public License v3.0.      │
│  [View licence]  [Source code]  [Third-party notices]     │
│                                                           │
│                                               [Close]     │
└───────────────────────────────────────────────────────────┘
```

* The attribution line is exactly "Based on Open Sound Meter by Pavel Smokotnin". The link opens the original project's repository in the browser.
* [Source code] opens this fork's repository, https://github.com/seth-gantz/Rigtune (`APP_SOURCE_URL`; a build without it hides the button).
* The icon is the app's own (D78). The version line names the commit in release builds (`APP_COMMIT`, set by the release workflow).
* [Third-party notices] shows `THIRD-PARTY-NOTICES.txt` in full, the file every package includes (D79).
* Third-party notices list Qt (LGPL-3.0 / GPL-3.0), Lucide (ISC), the inferno colour map (CC0), the ASIO SDK if built with it, and Music-Noise if included. For the ASIO SDK, the notices include its licence text and the BSD-style notice of its `host/` files.
* **Builds with ASIO** (Windows) also show, below the licence line, the ASIO Compatible logo (theme-matched official artwork, unaltered) and the line "ASIO is a registered trademark of Steinberg Media Technologies GmbH." Builds without ASIO (macOS, Linux) show neither (D21).
* No OSM logo, no "pay what you want" text, no App Store link or QR code (PARITY.md §6).

### 16.2 Calibrate SPL

```
Calibrate SPL — Main L (In 1)

 1. Put your calibrator on the mic and switch it on.
 2. Choose its level:  (•) 94 dB   ( ) 114 dB   ( ) Other [    ] dB
 3. Current reading:   −26.3 dBFS   ▮▮▮▮▯▯   steady ✓
                                                    [Cancel] [Calibrate]
 After calibrating:  0 dBFS = 120.3 dB SPL
```

* Uses OSM's existing calibration: Calibrate sets the measurement's gain so that its LA Slow level reads the calibrator's level, with 0 dBFS = 140 dB SPL before gain (`applyAutoGain()`, OSM's "94 dB" button). The reading is LA Slow; the line under it gives 0 dBFS in dB SPL once calibrated.
* Calibrate is enabled once the reading has been steady within ±0.5 dB (a spread of 1 dB) for 2 s. A reading below −150 dBFS (shown "—") is no signal and never steady.
* Opening the dialog starts measuring if it is stopped (as Start does) and resumes the measurement if it is paused (D68).
* One undo step, "Calibrate SPL of 'Main L'".
* Measure ▸ Calibrate SPL…, the SPL panel's header, its banner, and Setup step ③ of "Measure level and spectrum only" open it.

### 16.3 Preferences

One page with sections:
* **Appearance:** theme; interface size 100/125/150/175/200% (needs a restart; §17.3).
* **Units:** distance in metres or feet, defaulting to the system locale.
* **Session:** autosave on/off; restore last session at start.
* **Audio:** buffer and backend information. In builds with ASIO, the ASIO Compatible logo sits next to the backends line when ASIO lists an interface (§6.1, D80).
* **Privacy:** "RigTune does not connect to the internet". There is no update check in v1.

### 16.4 Unsaved changes

"Save changes to 'FOH Saturday' before closing?" with [Save] [Don't save] [Cancel]. Shown only when there are unsaved changes.

---

## 17. Accessibility and scaling

Target: WCAG 2.1 AA, applied to a desktop app.

### 17.1 Keyboard

* Everything is reachable and operable by keyboard. A 2 px focus ring in `accent` (7.8:1 on the dark window, 5.2:1 on the light one) goes round the item with the keyboard focus, 2 px outside it: a list's current row, a spin box or combo box as a whole. It is one ring for the window, drawn above everything, clipped by the view that clips its item and kept inside the window. It shows from the first key press and hides at a mouse click or touch, as browsers' `:focus-visible` (D71). Text fields keep Fusion's focus frame as well.
* Focus order follows reading order within each region. F6 moves between regions (§2). Esc closes the innermost popover, dialog or mode.
* Plots are focusable. Their keyboard controls are in §5.5.

### 17.2 Screen readers

* Every control has `Accessible.name` and a role. Tooltip text doubles as `Accessible.description`. A combo box or spin box is named for what it sets, not by its value. Popovers and sheets are named through the item that shows them, as Qt can't attach a name to a popup (`AppPopup`, D71).
* A trace row reads "Main L, live measurement, quality good 97 percent, visible".
* Meters expose their level as a value ("Input 1, −23 dBFS, clipping").
* The plots expose a text summary as the name of the plot column: "Magnitude and phase plots, 3 traces, 20 hertz to 20 kilohertz, crosshair at 1.25 kilohertz" ("crosshair (pinned) at" when pinned), with the range and crosshair for frequency plots only. Its description gives the keys. The readout box is accessible text.
* The test signal starting and stopping ("Test signal playing, Pink noise, −20 dBFS"), each new banner (device loss, calibration and the rest, §3) and clipping starting ("Clipping: In 2, In 4") are announced with `Accessible.announce`. Errors and clipping interrupt; the rest wait their turn (D71). Qt Quick has no live regions, which this section first assumed.
* Screen reader coverage is to be checked on macOS VoiceOver and Windows Narrator, by a person at each machine: the readings above, in this order, and the announcements. The automated checks (PLAN §4.2) read Qt's accessibility interface on Linux; VoiceOver and Narrator need a Mac and a Windows PC, which the machine that built Phase 4 did not have (PLAN §4.4).

### 17.3 Scaling and size

* Qt 6 follows the operating system's display scaling (100–200%).
* Preferences ▸ Interface size sets an extra application scale, applied through `QT_SCALE_FACTOR` before start-up. It needs a restart (D16). Every screen is checked at 100%, 150% and 200%, at the minimum window size of 960 × 540 logical pixels.
* Plot lines and text are drawn by the scene graph at device resolution, so they stay sharp at every scale.
* Checked in Phase 4: Setup's steps and the workspace's views at 960 × 540 at 100 %, 150 % and 200 % (`SETUPFLOW_SIZE`, tests/README.md). The SPL panel's level strip needs 96 px; with less, at the minimum size with a banner showing, the panel shows its tiles only.

### 17.4 Colour independence

* Status always has icon + word + colour.
* Trace identity has name + colour, with hover highlighting.
* **Values table** (plot `[⋯]` ▸ "Show values table"): a table of the visible traces' values at 1/3-octave band centres, 20 Hz–20 kHz. Its Copy button puts it on the clipboard as tab-separated text, the header row first, for a spreadsheet. It gives screen-reader users and colour-blind users the data without reading lines, and it relieves the light theme's low-contrast trace colours.

### 17.5 Motion

* Animations are short (≤ 150 ms) and used only for panels and popovers. Data is never animated.
* The "Measuring" pulse stops when the OS asks for reduced motion, which Qt 6.12 reports (`QStyleHints::accessibility()->motionPreference()`; D71). Otherwise it is a 1 Hz opacity change, not a flash.

---

## 18. Words

### 18.1 Writing rules

* Sentence case for labels and buttons ("Store snapshot", not "Store Snapshot").
* Always show units: "−18 dBFS", "12.35 ms (4.24 m)", "2.9 Hz bins".
* Messages say what happened, then what to do: "No signal on the reference input. Check the loopback cable from Out 1 to In 2."
* Name the channel or device the user can see ("In 2", "Scarlett 2i2"), not an internal index.
* No exclamation marks and no blame ("Couldn't find a clear peak", not "You failed to…").

### 18.2 Glossary: OSM terms and v1 labels

| OSM 1.5.2 | v1 label | Tooltip / note |
|---|---|---|
| Source | Trace | |
| Measurement | Live measurement | |
| Stored | Snapshot | "A frozen copy of a measurement, for comparing later." |
| Union (Average) | Average | |
| Union (Diff/Subtract) | Difference | Compare view |
| Generator | Test signal | |
| Data channel | Mic (input) | |
| Reference channel | Reference (input) | "The signal sent to the speakers, fed back into the interface by a loopback cable." |
| Loop | No loopback cable (internal reference) | |
| Transform mode / FFT power | Resolution (Basic), FFT size (Advanced) | §5.4 |
| Points per octave | Smoothing | §5.3 |
| Average type LPF / FIFO | Averaging (Basic), Averaging type (Advanced) | §5.7 |
| Estimated delay / apply | Find delay | |
| Offset | Reference gain | Scales the reference input (OSM's tooltip: "reference offset"). Calibrate SPL sets Gain, not this (D68) |
| Inverse | Flip magnitude | |
| Ignore coherence | Ignore coherence | |
| Numeric / Meters | SPL panel, tiles | §7 |
| Level chart | Level over time | |

---

## 19. Decisions taken

Each one is the simpler option, where the brief left the choice open.

| # | Decision | Simpler than |
|---|---|---|
| D1 | Panels collapse to overlays at fixed width breakpoints (Inspector < 1280 px, Traces < 1100 px); no other responsive behaviour | A fully adaptive layout |
| D2 | Test-signal fade-in is done in the app by stepping the generator gain (1 dB per 50 ms); Stop is immediate | Adding a ramp to the engine's generator (an engine change) |
| D3 | Undo/Redo are not on the toolbar (menu, palette, keys only) | Extra toolbar buttons competing with the measuring controls |
| D4 | Editing any built-in layout's plots turns it into Custom; built-in layouts cannot be changed | Editable built-ins with reset logic |
| D5 | Resolution choices are fixed FFT sizes (8192 / 16384 / 32768) at every sample rate; the real bin width and window length are shown | Sample-rate-dependent mapping |
| D6 | The crosshair readout box is pinned to a corner of the plot stack (switching sides), not a floating tooltip | Collision-avoiding floating tooltip |
| D7 | Quality badge = mean coherence at 1/3-octave centres 100 Hz–10 kHz; Good ≥ 90%, Fair ≥ 70% (OSM's threshold), Poor below | Frequency-weighted or user-configurable quality scores |
| D8 | Basic averaging maps to OSM's existing modes: Off / LPF 1 Hz / 0.5 Hz / 0.25 Hz; FIFO is in Advanced | New FIFO depths or new averaging math |
| D9 | Speed of sound fixed at 343 m/s (20 °C) | A temperature setting |
| D10 | Qt Quick Controls Fusion style with an app palette | A fully custom control style, or Material (touch-sized, OSM's look) |
| D11 | Dash patterns per trace deferred to v1.1; v1 relies on names, hover highlight and the values table | A dashed-line scene-graph material in v1 |
| D12 | Lucide SVG icons via Qt SVG | Building a new icon font |
| D13 | Platform UI font; Roboto no longer bundled | Bundling and licensing a font |
| D14 | Undo covers trace and settings edits only; view navigation is not undoable | Undo for zoom, pan and layout |
| D15 | The OSM name appears outside About only when naming the `.osm` file format (open banner, export menu) | Hiding which format a file is in |
| D16 | Interface size uses `QT_SCALE_FACTOR` and needs a restart | Live re-scaling of every component |
| D17 | Impulse layout is the impulse plot alone; other combinations through Custom | Fixed multi-plot impulse layouts |
| D18 | Setup level thresholds are fixed constants in one place (`SetupThresholds`), tuned in Phase 3 | User-configurable thresholds |
| D19 | No automatic detection of which input is the mic or the loopback; live meters plus "tap the mic" | Generating probe signals per output to auto-detect wiring |
| D20 | SPL panel follows the selected live measurement; one source at a time | Per-tile source selection |
| D21 | The ASIO logo and attribution appear only in builds that include ASIO (Windows): in About and next to the driver controls | Showing them on every platform |
| D22 | The remote protocol's `version` field carries the project version from CMake (`APP_GIT_VERSION` = `PROJECT_VERSION`). OSM sent `git describe --tags`; nothing in this code reads the field | Running `git describe` at configure time, with a fallback for builds outside git |
| D23 | The remote protocol keeps OSM's wire identifiers: `"api": "Open Sound Meter"` in server messages and the client's `"name"`, which the other side shows as the last connected client. They name the protocol, like the `.osm` format (D15), and keep v1.1's remote connection compatible with OSM 1.5 and its iOS companion. This app's interface shows the name only as what a connected OSM instance calls itself | Renaming them, which breaks compatibility |
| D24 | `bandLevels()` (ARCHITECTURE T19) is written in Phase 2 with the charts that use it, after `fixes` is merged; Phase 1 only moves the banding into the engine | Writing it in Phase 1 with the #134 sum, then again with the mean |
| D25 | Peak hold ("maximum since reset") is offered for the dB quantities only: RMS, Peak, Crest factor, Leq and Gain. OSM labels THD+N and Delay "max" under peak hold but never holds them (ARCHITECTURE T20) | Adding a hold for THD+N and Delay |
| D26 | ARCHITECTURE T3 (typed lists instead of the `QVariant` display lists) is done in Phase 3 with the view models that use the lists | Adding typed accessors in Phase 1 before anything uses them |
| D27 | `engine::Context` in Phase 1 has only what replaces the singletons (client, generator, sources, target trace, messages); `message` has no level, as OSM's messages had none; Measurement has no timerless constructor, because the offline runner's timer gate works without one | Building the full API sketch (configs, monitor, load/save) and a second Measurement constructor before they are needed |
| D28 | Parity on macOS and Windows (PLAN §1.6) is a report, not a gate: `parity.py report` lists, per quantity, how far the runner's sampled values are from the Qt 5 reference, and CI fails only on structural differences (missing cases or arrays, other sizes). The numbers are judged against the tests' tolerances by a person, and the judgement goes in the Phase 1 report. The tests-ci tolerances each bound one stage (one FFT bin, one coherence estimate, one deconvolution peak); a tolerance for the whole chain the runner drives would be a new derivation, that is, a new expectation. Linux with GCC 13 stays bit for bit | Deriving per-quantity tolerances for the whole measurement chain and gating CI on them |
| D29 | No `-Werror` anywhere, and no `APP_WARNINGS_AS_ERRORS` option. New code includes inherited engine headers, so their baseline warnings fail a `-Werror` build of new code (the offline runner failed on `fouriertransform.h:135`; MSVC `/W4 /WX` would fail on more). `cmake/check_warnings.py` holds a file not in the baseline to zero warnings, which covers all new code, on every compiler with a baseline section | Marking the engine's include directories SYSTEM for its consumers so that `-Werror` can stay on new code |
| D30 | Frequency plots draw OSM's B-spline through the band values, with OSM's ends (nothing below the centre of band 1; the last segment through an extrapolated point), as straight pieces built on the CPU: one per pixel, at most 16 per segment, as OSM's geometry shader drew it | Evaluating the spline per pixel in a custom shader |
| D31 | Lines are smoothed by 4× multisampling on the window (`QSurfaceFormat::setSamples(4)`) | Anti-aliased line geometry with feathered edges in a custom material |
| D32 | The spectrogram is one texture of 1024 columns, evenly spaced in log frequency over the frequency axis's limits (12 Hz–96 kHz), by 256 rows; zoom and pan only choose the part shown. Each column interpolates the band levels linearly in log frequency. Smoothing Off uses 1/48-octave bands for it. A frame that comes after several updates writes the current data into each row it missed | Re-rendering the columns for each view, one column per bin, or keeping every update's data until a frame |
| D33 | The coherence fade's floor is a fixed alpha of 0.2, and the coherence plot itself is never faded | A floor setting |
| D34 | The crosshair, its pinned marker and the pointer handling (hover, click to pin, drag to pan, wheel to zoom, double-click to reset) are QML items over the plot | A scene-graph crosshair item in C++ |
| D35 | Line joins are mitred; a turn sharper than 120° gets a bevel (a mitre there would spike past the point) | Round joins |
| D36 | Where a line has more points than pixels (smoothing Off, long impulse responses, level history), each pixel column keeps its first, lowest, highest and last point | Drawing every point, or a level-of-detail cache |
| D37 | Level over time keeps its samples in the plot: one per source update while the plot exists, 8192 of them (11 minutes at OSM's 80 ms update), and starts again when its curve, time or quantity changes. The gallery's default span is OSM's last 60 s; the SPL panel's 10 minutes and its pause come in Phase 4 | A history buffer in the engine |
| D38 | Charts are one item per plot family (`FrequencyPlot` for magnitude, phase, coherence, group delay and RTA line or bars; `TimePlot` for impulse, step and level; `Spectrogram`), each drawing all its traces, instead of the item per element in PLAN §2.1 (`TraceLineItem`, `BarsItem`) | Composing a plot from separate trace, bar and grid items with their own axes wiring |
| D39 | The values table reads each trace at the 31 IEC 1/3-octave centres from 20 Hz to 20 kHz by interpolating the band values linearly in log frequency (phase as a complex value), at the plot's smoothing | Banding the data again at 1/3 octave for the table |
| D40 | The charts need one of Qt Quick's GPU backends (OpenGL, Metal, Direct3D, Vulkan). Its software backend, which `QT_QPA_PLATFORM=offscreen` and `QT_QUICK_BACKEND=software` select, draws no geometry nodes, so the plots are empty there; Phase 3 shows a message when the window runs on it | A QPainter fallback (CLAUDE.md rule 6 rules out QPainter for live charts) |
| D41 | Numbers in labels and tables write negatives with the minus sign (U+2212), as this document does, and a value that rounds to zero without a sign ("0.0 dB", not "−0.0 dB") | Leaving `QString::number`'s hyphen and signed zero |
| D42 | The input monitor's peak is the largest sample of the last second (the Slow meter's window), and Setup step ③ compares that peak with its thresholds; levels below −160 dBFS read as no signal (−∞), below a 24-bit converter's −144 dBFS, so the meter's rounding residue after a loud signal never shows as a level | The Fast window's peak (125 ms), which flickers between the thresholds on music or noise; a separate peak-hold timer |
| D43 | The test-signal level is OSM's generator gain: a ceiling for the signal's peaks in dBFS (OSM scales each signal so its peaks reach full scale at 0 dB). On the simulated loopback, pink noise at −20 reads −35.8 dBFS on the Slow (1 s RMS) meter and about −24 dBFS peak. The label stays "dBFS"; the tooltip says "Peaks reach this level. Pink noise averages about 16 dB lower." | Converting to an RMS level, which needs each signal's crest factor (new math) |
| D44 | A trace's section is fixed when it is added: measurements in LIVE, snapshots in SNAPSHOTS, an Average or Difference in LIVE if any input is live (or it has none) and otherwise in SNAPSHOTS, any other kind in LIVE | Moving rows between sections as their inputs change |
| D45 | Find delay applies the estimated delay at once, then reads the quality badge 3 s later, when Long averaging (low-pass 0.25 Hz) has settled to 1 %. Below Fair (70 %) it puts the old delay back and shows the message of §5.7. Setup step ④ uses the same check. Average traces use OSM's Union defaults (vector average) | Judging the peak before applying it (coherence measured at the old delay says nothing about the new one), or a new peak-prominence measure |
| D46 | A snapshot's Notes start empty. The settings summary OSM writes into a stored measurement's notes is replaced by the read-only "Measured with" line (§5.7), kept in the session's `app` part | Parsing OSM's notes text back into fields |
| D47 | The status bar's meters read the input monitor on the first live measurement's device. Where a backend will not open that device twice, the measurements' own Z Slow peaks stand in, and the app latches CLIP itself | One input monitor per device |
| D48 | Setup's mic row has one line the §6.3 table leaves out: loud enough (20 dB or more above the room) with the peak at −3 dBFS or above reads ! "The mic is very hot. Turn down its input gain a little." | Falling through to "Good" with the peak near clipping |
| D49 | Step ⑤ is outside steps ③–④, so the test signal stops there (§6); Finish starts it again, with the usual fade-in, if it was playing as step ④ was left (§6.5's "keeps playing") | An exception to the signal rule for step ⑤ |
| D50 | Until Phase 4, the commands it brings (Import, the Export items, Undo, Redo, Compare, Calibrate SPL, Save layout as preset, Wavelength calculator) are in the menus and the palette, disabled, with the reason "Comes in a later version." All of them work in v1; §20's no-placeholder rule is about v1.1 features. Phase 4 turned each on as it landed: Undo, Redo, Compare, Export ▸ Session as OSM 1.5 file, Calibrate SPL, Save layout as preset, Import, Export ▸ Snapshot, Export ▸ Plot image and, last, Wavelength calculator (D73). None is disabled for this reason now, and the reason's text is gone | Menus that change shape between phases |
| D51 | The status bar's CPU figure is the process's share of the whole machine (100 % = every core busy) | Per-core percent, which passes 100 % on a multi-core machine |
| D52 | The Traces panel's order lives in the view model and the session's `app` part; the engine's source list keeps the order items were added in. Phase 4's `.osm` export writes the panel's order | Reordering the engine's list on every move |
| D53 | §16.4's question comes before New, Open and Open recent whenever the session has unsaved changes. Quit asks for a session with a file, and for an untitled one only when "Restore last session at start" is off: otherwise the untitled session reopens at the next start | Asking at every Quit of an untitled session that would come back anyway |
| D54 | Below D1's widths, Ctrl+Alt+1 / Ctrl+Alt+2 and the View menu items open the panel as an overlay over the plots and leave the docked setting alone; Esc or a click outside closes it. The view model forwards panel commands to the window, which knows its width | A second setting for the overlay, or toggles that do nothing at narrow widths |
| D55 | Toolbar and row buttons take focus on Tab only, not on click, so Space keeps starting and stopping measuring after a click. A button or list that has focus from Tab takes Space for itself | Space pressing whichever button was clicked last |
| D56 | Lucide icons are tinted with Qt's `IconImage`, in one component (`Icon`); a plain `Image` draws `currentColor` as black | A recoloured copy of each SVG per theme |
| D57 | A plot's ⋯ settings (§5.2) last while the layout stays. They are not saved in the session; layout presets keep them (§13, D69) | Saving them now in a format Phase 4 may change |
| D58 | The engine's magnitude is a low-pass average of each frame's \|D\|/\|R\|, so step ③'s seconds of room noise and each fade-in stay in it for tens of seconds (+4.7 dB at 3.6 kHz in the Quick Test). Setup resets the measurement's averages once the signal is steady: as step ④ starts, and after Finish. The averaging itself is unchanged (CLAUDE.md rule 1) | Leaving a biased transfer function after Setup; changing the engine's averaging |
| D59 | The Traces panel is 330 px wide by default (240–420 px), with 24 px row buttons, so the default names fit beside the badge, the eye and ⋯: "Measurement 1" on the selected row, which also shows the delete button, and a snapshot's "Measure @ 20:08". Measured at 14 px, "Measurement 1" is 100 px in Inter and 109 px in DejaVu Sans, the widest of the fonts tried; the selected row leaves it 117 px, and a snapshot's row 144 px. `tst_setupflow` fails when a default name is cut. At 300 px the selected "Measurement 1" was cut, as was a snapshot stored at 14:22 though not one stored at 10:31 (the figures are proportional); at 260 px names were cut to "Me…" | 300 px, with default names cut short |
| D60 | Text fields, menus, and check and radio boxes use a `field` token (§9.1) rather than the chart surface: Fusion fills the boxes with it, lightened. Their outlines are 1.6:1 (dark) and 1.7:1 (light) on the panel, under WCAG 1.4.11's 3:1; the check mark is 5.9:1. Phase 4's accessibility pass gave them a 3:1 outline (D71) | A custom style for every control in Phase 3 |
| D61 | With a query, the command palette lists matches best first, without group headings; the empty query is grouped (Recent, then the menus) as §11 says. The shortcut sheet shows a key pair as "↑ / ↓" and wraps long actions | Headings that repeat as the menus interleave |
| D62 | The toolbar's text buttons become icons below 1180 px, or 1340 px while the signal plays, since the signal group grows by about 160 px (§5.4) | One threshold, with the toggles cut off while playing |
| D63 | When Play's fade-in ends, or a lower level set during the fade cuts it short, the app resets the averages of the measuring transfer functions: live measurements with a reference input or the internal reference, not RTA only, not paused. The app cannot tell which input carries the test signal (D19), so every measurement with a reference counts. A level change while playing takes effect at once and resets nothing, and neither does Stop. Without the reset, the frames from before the signal and from early in the fade stay in the low-pass averages: in `tst_viewmodels`, 4 s after the fade two bins' averages were still below zero, so two bands had no dB value. The averaging itself is unchanged (CLAUDE.md rule 1). PLAN.md open question 19 | Keeping the averages, as OSM does, and pressing R by hand |
| D64 | The Setup assistant's changes (§3) are not an undo step: it is a guided flow with its own Back and Cancel, and it changes one measurement and the signal over several pages. New measurements, from any command, follow Start and Stop rather than starting at once (a Phase 3 gap) | One step for the whole assistant at Done; recording each page |
| D65 | An undo step keeps only the values it changed (a trace's settings, colour slot, visibility, RTA only) and puts back only those; a deleted trace stays in its step as the same object, measuring stopped, until history drops the step, then it is destroyed. Merging runs from the last change | Restoring a trace's whole state (it would undo the Setup assistant's later changes too); deleting at once and recreating from JSON |
| D66 | Compare (§8). Its difference plot showed magnitude only until open question 20 was answered: the engine's phase for Subtract was mirrored in about half the bins (U19), and fixing that changed the measurement math (CLAUDE.md rule 1). Fix 21 was approved and applied; D76 adds the phase difference. Of two live traces or two snapshots, the one made later is A. The difference plot takes a quarter of the stack, ±12 dB, and the readout gives it a magnitude-only row. While comparing, Esc first cancels a rename, unpins a pinned crosshair or closes a popover, then leaves Compare; it narrows a multiple selection only once Compare is over, since that selection is what Compare was made from | Showing the engine's phase difference now; hiding the phase of kept Difference traces too (OSM shows it); a window-wide Esc that took Esc from the rename field and the crosshair |
| D67 | OSM 1.5 files (§15). The app takes a session's groups apart when it opens it: each member joins the list in its group's place, named with the group as a prefix, and the group's own keys are kept aside; saving in either format gathers the members still there back into their group, in their order, at the place of the first. A one-snapshot or equaliser file adds its trace to the session, as OSM does, as an undo step; a UUID the session already holds gets a new one. After an `.osm` session, Save asks for a file in the new format. Before anything is loaded, the app refuses values the engine would load without checking (fuzzing under UBSan and ASan found each): a number for an enum that the enum does not declare, a measurement delay beyond OSM's ±96 000 samples, a sample rate outside 1 Hz to 768 kHz, a Union count outside OSM's 2 to 10, a filter order outside OSM's 1 to 10, calibration rows of fewer than three values and impulse rows of fewer than two | Group folders in the Traces panel (v1.1, PARITY.md); dropping groups on save; replacing the session with the snapshot; loading such values and hoping |
| D68 | SPL panel and Calibrate SPL (§7, §16.2). OSM's "Offset" scales the reference input (its tooltip says "reference offset"), and its SPL calibration, the "94 dB" button, sets the gain (`applyAutoGain()`); the Phase 0 docs had mapped "Offset" to a "Level offset" set by Calibrate SPL, which the Inspector now calls "Reference gain". A measurement counts as calibrated when its gain is not 0 dB: then RMS, Peak and Leq read in dB SPL (dBFS + 140 + gain, OSM's fixed offset), and before that in dBFS. The panel follows the current trace when it is a live measurement, else the first live one. A change of the measurement's gain starts Leq and the holds over, since what they held was measured at the old gain. The dialog starts measuring (Start) and resumes a paused measurement, as reading a level needs it running; a reading below −150 dBFS, which Format writes "−∞", is no signal, so a silent input (about −3000 dBFS) cannot be calibrated to a gain of thousands of dB. The tiles and their limits are a preference, not part of the session; a fifth to eighth tile starts as LA Slow, LZpeak Fast, Crest factor A Fast and Time. The level strip shows LA, LC or LZ, Slow or Fast, over 1, 5 or 10 minutes. THD+N reads in percent, two decimals below 1 % (U21; open question 21 answered yes) | Calibrating with the reference gain (it does not scale the level meters); calibrated as a separate flag in the session; tiles in the session file; OSM's "‰" text |
| D69 | Presets (§13). An I/O preset holds one measurement, the selected live one or the first, as Setup's does. Loading an I/O or analysis preset is one undo step for the measurement; the sample rate, the test signal's outputs and the smoothing stay as loaded, since undo leaves those settings alone elsewhere (§14). Loading a layout preset is not a step: layouts are navigation (D14), which refines §13's first "loading a preset is undoable". Neither is the start-up preset, as Setup's changes are not (D64). The Analysis preset row is one menu button, the presets, Save as preset…, Apply to all live measurements and Manage presets… in its menu: the Inspector's value column is too narrow for a second button. Manage presets lists saved presets only, and saving over a name replaces it after a note, while renaming onto one is refused. Each measurement keeps the path of the calibration file last loaded into it, for I/O presets; one from a session file has none. Setup's I/O preset now holds the gain and reference gain, applied once at step ②, before Calibrate SPL can set the gain. Values are checked on loading and importing with the `.osm` rules (D67), plus a FIFO depth of 1 to 128 (the Inspector's range), input and output channels below 1024, levels within ±1000 dB, and a smoothing and layout the app has. Setup step ①'s list stays a plain picker; presets are managed from Manage presets | Undoing a layout load; a separate [Save…] button (it left the menu button about 70 px); listing built-ins in Manage presets; refusing a taken name on save |
| D70 | Import and export (§15). **Reading:** the engine's readers are OSM 1.5's import code, unchanged but for fix 22 (an impulse file's non-numeric lines, such as a header, are skipped as the transfer-function reader skips them; U22); the app only chooses which to call and with which separator. The kind and separator come from the extension and the content, not the extension alone as in OSM, so a `;`-separated file with decimal commas or a space-separated FRD file reads; "Which column is which?" is asked only where the content can't tell (two evenly spaced columns, no header naming them). OSM 1.5's scale rule stays: a file whose largest level is above 30 dB is read as absolute (dB SPL), otherwise as relative. **Checks** before a snapshot is added: files up to 64 MiB; WAV headers checked before the engine reads them, as it would read past a short file or a block size of 0 forever and stops on 8-bit and other sample sizes (RIFF/WAVE, a 16-byte format chunk before the data, PCM 16/24/32 or float 32, at least one channel, a block size matching them, 1 Hz to 768 kHz, data within the file, at least 3 frames); then what the engine read: finite values, frequencies ≥ 0, at least one row, and impulses of at least 3 samples. An imported snapshot takes a colour slot no trace uses (§9.2), since it has no measurement to take one from. **Writing:** the engine's writers, except that a text export's first line names this app (`Created with RigTune`), not OSM (CLAUDE.md rule 7). WAV is offered only when the impulse's sample spacing gives a rate of 1 Hz to 768 kHz, as `saveWAV()` divides by it. **Plot image:** the plot area grabbed at 2× its size, with a legend drawn only during the grab; the readout moves to the top right for it; a pinned crosshair stays and the pointer's goes, as the pointer is on the menu or the button when the export starts. The OSM quirk that turns a header line of an impulse text file into a sample of 0 at 0 ms is kept and tracked as U22 (tests/README.md, PLAN.md question 22). The "*" OSM writes for a level it can't show reads back as 0 dB, as in OSM | Fixing the separator by extension; asking about the columns for every two-column file; refusing files that need the scale rule; drawing the legend into the live plots; a separate image renderer |
| D71 | Accessibility (§17). **Outlines:** the app's style `App.Style` (`app/ui/style/`) is Fusion with the outline of text fields, text areas, spin boxes, check boxes and radio buttons drawn in a new `fieldOutline` token, 3.1:1 or more on every surface (§9.1); a focused control keeps Fusion's highlighted outline. Combo boxes keep Fusion's panel: they look and read as buttons, and their text and arrow identify them. **Focus ring:** one item in the window's overlay follows the active focus item to what Tab reached, with focus-visible behaviour from an application event filter in `AppearanceViewModel` (a key press shows it; a click, touch or tablet press hides it). **Announcements:** `Accessible.announce` (Qt 6.8 and later) from one `Announcer` item: new banners, the test signal starting and stopping, clipping starting; errors and clipping are assertive, the rest polite. **Names:** a popup is named through the item that shows it (`AppPopup`), as `Accessible` attaches only to items. **Plot summary:** `LayoutViewModel::plotSummary()`, the plot column's name. **`criticalText`:** a token for error text, as dark `critical` (4.0:1) is enough for graphics but not for text. **Reduced motion:** Qt 6.12's motion preference stops the pulse. **Values table:** Copy, as tab-separated text. **Checks:** a walk of the accessibility tree fails on a reachable control with no name or named only by its value; the keyboard test checks the ring round each F6 region; `cmake/check_contrast.py` checks 88 colour pairs | Restyling every control; a focus frame per control; a hidden text item as a live region; announcing level changes; outlining combo boxes |
| D72 | Phase 3's two gaps (PLAN §4.4). **Plot hover:** `FrequencyPlotItem::traceNear()` reads each trace's bands with the plot's own settings, as the crosshair readout does, and takes the value at the pointer's frequency as the values table reads it (straight between band centres, where the line is a spline through them, so the two can differ by a pixel or so where the response bends sharply), with the phase rotated and wrapped and an RTA bar's top as drawn; the nearest within 6 px wins, the trace drawn on top on a tie. Not while dragging, and not in Compare's difference plot, whose trace has no row. A plot clears only the highlight it set, so the Traces panel's own hover is left alone. **Shortcut sheet:** Export PDF with `QPdfWriter` (Qt Gui), A4, black on white, a group kept on one page where it fits; printing is left to the PDF viewer, as Qt's print dialog needs Qt Widgets and Print Support, which the app does not otherwise use. The PDF holds every shortcut, whatever the search shows | Hit-testing the drawn geometry on the render thread; a print dialog; Letter-size pages by locale; exporting only the rows the search shows |
| D73 | Parity review's two gaps. **Octave steps** sit under the sine's frequency, as OSM's buttons, and step whole hertz (halving an odd frequency rounds: 12 001 Hz to 6001 Hz). The generator view model keeps the sine and sweep frequencies it last asked for and shows those: the engine applies a frequency on its own thread later, so reading it back at once showed the old value, and two quick Octave down clicks both stepped from it. **Wavelength calculator** is a modal dialog, like the app's other dialogs; one frequency holds its state, so converting back and forth does not drift. Lengths in feet use the exact 0.3048 m foot (OSM multiplied by 3.281) | A non-modal calculator panel beside the plots, which would need its own rule for keyboard shortcuts while open |
| D74 | The parity review's plot settings (§5.2). **Spectrogram:** rows are coloured as they are written, so a new dB range starts the history again rather than recolouring it; paused, it adds no rows and resuming adds none for the updates it missed. OSM's mid dB point has no counterpart: the inferno map (§9.5) runs from one end to the other. **Level over time** in Custom takes the SPL strip's metrics (A, C or Z with Slow or Fast) and OSM's RMS or peak. **RTA style** stays line or bars: OSM's third style, "lines" (a vertical line per FFT bin), is close to bars at 1/48 octave and is not carried over. **Pinch** zooms the frequency or X axis around the fingers, as the wheel does. **Set range…** is a dialog with the axes' numbers; the axes' own limits still apply | Recolouring the stored history on a range change, which needs the levels kept as well as the colours |
| D75 | **Device lost** (§3): when an input interface leaves the device list while measuring, the app stops measuring (the global Stop) and shows the banner with the name the interface had. Reconnect starts again if it is back, and otherwise shows the "is not connected" banner; Choose interface… opens Setup. The banner is the only sign: the rows show the measurements stopped, as Stop does, so PARITY's "red badge" is not added. The simulated interface gained `setConnected()` to test this | A per-row error badge, which would need its own state for a measurement whose stream failed |
| D76 | **Compare's phase difference** (§8), once fix 21 made the engine's phase right (U19, open question 20): a plot of its own, "Phase difference A − B", directly below Phase when the layout has one, and a phase value in the readout's difference row. The two difference plots then take a fifth of the stack each. Kept "Difference N" traces and Subtract or Diff traces from files have the right phase too, from the same engine code | A second panel inside the difference plot, as §8 first said: it needs a plot frame with two Y axes, while a plot of its own reuses the Phase plot as it is |
| D77 | **The name, RigTune** (PLAN.md open question 2), and what follows from it. `APP_NAME` "RigTune" is what the interface and installers show. `APP_ID` "rigtune" is the organisation and application name Qt files things under, so it names the settings (the platform's native store) and the data folder (presets, autosave, logs), and also the log file `rigtune.log`, the session format (`"format": "rigtune.session"`) and its extension `.rigtune`. The executable is `RigTune.app` and `RigTune.exe` on macOS and Windows, and `rigtune` on Linux, as each platform names them. The reverse-DNS identifier (`APP_BUNDLE_ID`) is a separate variable, so changing it moves no settings. It comes from the fork's URL (open question 10), as `io.github.<owner>.<name>`: `io.github.seth-gantz.RigTune` for the macOS bundle; on Linux (desktop file, AppStream data, icon name) `io.github.seth_gantz.RigTune`, because AppStream asks for "_" in place of "-" and macOS allows no "_". | One identifier for everything, so that changing the domain would move every user's settings |
| D78 | **The app icon** (`packaging/icons/rigtune.svg`): a plot on a dark rounded square, with a ragged amber response and a smooth blue one over it, the system before and after tuning. One drawing on Apple's 1024 grid (an 824-unit body) serves every platform. `packaging/icons/make_icons.py` renders it with `tools/icon-render` (Qt Svg) and packs the PNGs into `rigtune.icns` and `rigtune.ico` with the standard library; the outputs are committed, so building needs neither. | Artwork drawn for each platform (full-bleed on Windows and Linux), or a build step that needs the renderer |
| D79 | **Third-party notices** (§16.1): one file, `THIRD-PARTY-NOTICES.txt`, that the build writes from `packaging/THIRD-PARTY-NOTICES.txt.in` and the unchanged licence texts in `third_party/` (Lucide's; in ASIO builds the SDK's `LICENSE.txt` and the notice of its `host/` files). About shows it in full and every package includes it, next to `LICENSE.txt`. Qt is named under its GPL-3.0 option, so the GPL text is the one licence it needs; for the code inside Qt the file points to Qt's own list. The AppImage adds the copyright files of the Ubuntu libraries it bundles (`packaging/linux`). The file does not name Open Sound Meter: the credit is About's line (CLAUDE.md rule 7). | A notices text kept by hand in About and copied into each installer |
| D80 | **Driver and the ASIO logo** (§6.1, §16.1, §16.3). Setup step ① shows Driver when the input interfaces come from two backends or more (WASAPI and ASIO on Windows; never on macOS); the Interface list then holds the chosen backend's interfaces, and choosing an interface sets its backend. Driver names ASIO "ASIO®". In builds with ASIO, the ASIO Compatible logo (`AsioLogo`: the unchanged artwork for the theme, 48 px tall) sits beside Driver, in About, and beside Preferences ▸ Audio's backends line. Preferences has no second driver choice: Setup is where the interface is chosen, and the logo sits by the line that names ASIO. Not built yet: step ①'s [Open control panel] for ASIO (it needs the SDK's `ASIOControlPanel()` in the engine's ASIO plugin, and a Windows machine to check it; PLAN.md Phase 5). The interface summary writes its English plurals out ("1 input", "5 inputs"): `%n input(s)` reads "(s)" without a translation file, and the app loads none. | A driver choice in Preferences as well, or the ASIO devices mixed into one Interface list with no backend shown |
| D81 | **The packages** (PLAN.md Phase 5, `packaging/README.md`). **Linux:** an AppImage built on Ubuntu 22.04, the oldest Ubuntu with the glibc Qt 6.12 needs (2.34), since what it bundles must be no newer than the oldest system it runs on. Its compiler is GCC 12, not the reference's GCC 13, so the release job runs the tests and the offline runner's per-quantity report on its own build; bit-identity stays CI's check of the GCC 13 build. Only the X11 platform plugin and no platform theme: Wayland desktops use XWayland, and a bundled GTK breaks on other distributions. The tools and the AppImage runtime (which appimagetool would otherwise download unpinned) are pinned in `packaging/tools.sha256`. **macOS:** universal (arm64 and x86_64) for macOS 13, Qt 6.12's oldest, set in the release job only so CI's build keeps its flags; signed ad hoc inside out, no hardened runtime, not notarised (the README explains Open Anyway). **Windows:** an Inno Setup installer, per user without administrator rights by default (all users on request), with a fixed AppId; the licence and notices on an information page, not "I accept" (GPL-3.0 §9 asks no acceptance to run); the Visual C++ runtime next to the app; no file associations (the app opens no file given on its command line); a portable zip of the same folder. Every package holds `LICENSE.txt` and `THIRD-PARTY-NOTICES.txt`. The workflow never publishes; smoke tests start each package on fresh runners with `--version` and a screenshot. | Flatpak or Snap; a Developer ID-signed, notarised app (needs a paid Apple account: the README route until then); an MSI made with WiX; an "I accept" licence page |
| D82 | **The branding check** (PLAN.md Phase 5, `packaging/branding/check_branding.py`). It reads every file of a package as bytes, binaries included, in UTF-8 and in UTF-16LE (Qt's and the compiled QML's strings), for the original name in any case and with or without a space, `_` or `-`. The name may appear only inside About's attribution, the banner after opening an `.osm` file (D15), and as the remote API's identifier (D23), the bare name as a string of its own. PLAN.md's third allowed string, the original project's URL, needs no entry: `github.com/psmokotnin/osm` does not contain the name. The original project's images are found by SHA-256 and by a 64-byte probe, whole or embedded (`branding/old-images.txt`, from the tree before they were deleted). Windows packages must contain the ASIO trademark sentence. The installer's payload is compressed, so for Windows the check reads the folder the installer is made from, its script and information page, and the zip. | Checking only the metadata files (misses the program's strings); unpacking the installer with innoextract (another tool to pin) |
| D83 | **Where the plot stack's empty state sits** (§5.9). In the middle of the plot area, but never over a plot's header row, which holds its name and [⋯]: the card is centred in the body of the plot that holds the middle of the area, below that plot's 24 px header. With an even number of equal plots, the middle is where a header starts, and a centred card's button covered that plot's [⋯] once its name was wide enough (CI found it on Ubuntu, whose DejaVu Sans is wider than Inter). With one or three plots it sits where it did. The simpler choice than moving the card out of the plots or laying the headers over it. `tst_setupflow` checks the card clears every header. |
| D84 | **Where "Test signal to" starts** (§6.1). At Same interface, unless Setup opens on a live measurement: then at the output that measurement's setup chose, which the generator still uses. The generator starts on the system's default output, and Setup took that as a choice: on a computer with built-in speakers, picking the interface still sent the test signal to the speakers (CI found it on macOS, whose runners have audio devices). The simpler rule than remembering the output per interface. `tst_viewmodels` checks both cases with a computer's own backend. |

---

## 20. Not in v1 (no placeholders in the interface)

The v1.1 features listed in PARITY.md get no disabled buttons or "coming soon" entries in v1. The only exception is the Inspector note for trace types opened from `.osm` files. These features are:
* the Tune view (virtual EQ on the magnitude plot, per-filter bypass #122);
* target curves (#125);
* crossover alignment;
* PipeWire and JACK;
* the remote connection to the iOS companion app;
* SMAART API compatibility (#132);
* dash patterns (D11);
* an update check.
