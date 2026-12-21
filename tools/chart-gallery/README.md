# chart-gallery

A development tool, not shipped (docs/PLAN.md §2.2). It shows every chart
the app has, with synthetic data, in either theme and at any interface
scale, and a stress page that runs four live transfer-function measurements
through the real engine. Its QML is the module `App.Gallery` in
`app/ui/gallery/` (CLAUDE.md rule 5). It is built when `APP_BUILD_UI` and
`APP_BUILD_TOOLS` are on (both are by default).

```sh
build/tools/chart-gallery/chart-gallery [--page <name>] [--theme dark|light]
    [--scale <factor>] [--size 1280x800]
    [--screenshot file.png [--delay ms]]
    [--benchmark [--duration s] [--warm-up s] [--check]]
```

| Page | Shows |
|---|---|
| `tf` | The transfer-function stack: magnitude, phase and coherence of the simulated interface's four mics as a settled measurement would show them (`engine/audio/plugins/simulated.cpp`: a +6 dB peak at 1 kHz; 6 dB down with an 80 Hz high-pass and a dip at 3 kHz; a 6 kHz low-pass; inverted, with +4 dB at 200 Hz), with coherence falling at the ends and the fade |
| `groupdelay` | Group delay of the same traces |
| `rta` | RTA as a line and as bars with peaks |
| `impulse`, `step` | Impulse response (linear and log) and step response |
| `table` | Magnitude with its values table |
| `level` | Level over time of four live measurements |
| `spectrogram` | One live measurement's spectrogram, with its RTA |
| `stress` | Four live transfer functions at 48 kHz, FFT 16384, with the crosshair sweeping |

The pages above `level` use fixed data. The live pages use four
Measurements on the simulated interface (`engine/audio/plugins/simulated`):
pink noise as the reference, and each mic the reference through a filter, a
delay and its own noise.

`--scale` sets `QT_SCALE_FACTOR` (DESIGN.md D16). `--screenshot` saves the
window after `--delay` ms and quits; `screenshots.sh` takes every page in
both themes:

```sh
tools/chart-gallery/screenshots.sh build/tools/chart-gallery/chart-gallery shots 1 2
```

## --benchmark

Opens the stress page and measures for `--duration` seconds (default 60),
after `--warm-up` seconds (default 5), the metrics of PLAN.md §2.4:

| Metric | How | Target |
|---|---|---|
| GUI-thread stall | Gaps between the ticks of a 1 ms timer on the GUI thread | max ≤ 100 ms, 99th percentile ≤ 20 ms |
| Frame interval | `QQuickWindow::frameSwapped` timestamps | 99th percentile ≤ 33 ms |
| Lock hold | Time each chart holds a source's data lock (`ChartStats`) | reported; above 2 ms prompts a design review |
| CPU | Process CPU time over wall time; one core is 100 % | reported |
| Transforms | The measurements' transforms against the number expected from their 80 ms timer | reported |
| Simulated interface stalls | Times the simulated interface fell more than 500 ms behind the clock and skipped ahead | 0 |

It prints one JSON line and a table, including the platform, the graphics
API, the MSAA sample count and the adapter. `--check` exits with status 2
when a target is missed. The probe is `app/benchmark/` (the library
`app_benchmark`); the app has the same option for its workspace
(PLAN.md §3.3): `app --benchmark` times the start, then runs four transfer
functions with both panels open.

The adapter matters: on a machine without a GPU (CI runners, virtual
machines) Qt Quick renders through a software rasteriser, which competes
with the measurements for the CPU. On Linux that is Mesa's llvmpipe, which
starts one thread per core unless `LP_NUM_THREADS` says otherwise; the
benchmark records the variable when it is set. With four measurements on
four cores, llvmpipe's default makes about 1 % of frames take 45–75 ms;
with `LP_NUM_THREADS=2` the same run meets the targets (PLAN.md §2.4, open
question 18). Without a display server the window cannot open; on Linux
run under `xvfb-run`. Xvfb has no vertical sync, so frames are not paced to
60 Hz there.
