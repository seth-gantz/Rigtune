# Architecture

This is the target architecture for **RigTune**. It records how the code is split between the measurement engine and the interface, and every place in the inherited Open Sound Meter (OSM) 1.5.2 code where the two are tangled today.

The name (PLAN.md open question 2) lives in CMake variables: `APP_NAME` ("RigTune", as shown), `APP_ID` ("rigtune": the Linux executable, the settings and data folders, the log and the session format) and `APP_BUNDLE_ID` (the reverse-DNS identifier, `io.github.seth-gantz.RigTune`, from the fork's URL; on Linux with "_" for "-"). `APP_SOURCE_URL` is the fork's repository. DESIGN.md D77 records the choices.

Status: written in Phase 0 from a read of `src/`, `qml/`, `OpenSoundMeter.pro` and `tests/` on branch `v2` (started from `tests-ci`, OSM v1.5.2 + tests). Nothing has been moved yet.

## 1. Layers

```
┌──────────────────────────────────────────────────────────────┐
│ app/ui/            QML only (Qt Quick, Controls, Layouts)      │
│                    talks to view models, never to the engine   │
├──────────────────────────────────────────────────────────────┤
│ app/viewmodels/    thin QObjects: properties, list models,     │
│                    commands, undo stack                         │
│ app/charts/        C++ QQuickItems drawing on the scene graph  │
│ app/persistence/   settings, presets, session files (.osm in,  │
│                    own format in/out)                           │
│ app/platform/      CPU meter, file associations, window state   │
├──────────────────────────────────────────────────────────────┤
│ engine/            static library, Qt::Core + Qt::Network +    │
│                    Qt::Gui (QColor only); no Qt Quick or QML     │
│   audio/  generator/  math/  source/  meta/  container/          │
│   remote/  abstract/  shared/  analysis/  context/  io/          │
└──────────────────────────────────────────────────────────────┘
```

Rules:

1. `engine/` links only `Qt6::Core`, `Qt6::Network` and `Qt6::Gui`. `Qt6::Gui` is there for `QColor` alone; no `QGuiApplication`, `QWindow`, `QPalette`, `QImage` or painting. A CMake check fails the build if an engine target links anything else, and CI greps `engine/` for `QtQml`, `QtQuick`, `QML_ELEMENT`, `qmlRegister` and `QApplication`.
2. QML never sees an engine type. View models expose plain values (`QString`, `double`, `bool`, `QColor`, enums declared in the view model), list models and invokable commands. Engine pointers stay in C++.
3. The chart items in `app/charts/` are C++. They read engine data directly, on the render thread, through a narrow read-only interface (section 5). QML only places them and binds view-model properties (visible traces, axis ranges, smoothing).
4. Persistence (QSettings, presets, recent files, autosave) is app-side. The engine takes plain configuration values and emits changes. It never reads or writes QSettings.
5. There are no process-wide singletons in the engine. One `engine::Context` owns the audio client, the generator and the source list, and passes them to whoever needs them. Tests create their own `Context`.
6. The measurement math does not change while porting. Moving a file, renaming a class or replacing an include is fine. Changing a formula, a constant, a buffer size or the order of operations needs a test that shows why, and your approval.

## 2. Engine contents

*Phase 1 moved these files with `git mv` (commit "engine: move the engine sources from src/ to engine/"). The "From OSM" column gives their path on `tests-ci`. Within each directory, file names are unchanged; `inputdevice`, `sourcelist` and `targettrace` went to `engine/source/`, `armmath.h` to `engine/math/`, and `logger`, `notifier`, `profiler`, `atomic.h` and `wavfile` to `engine/common/` (`wavfile` stayed there in Phase 4; see "file input and output" below). `src/chart/frequencybasedserieshelper` became `engine/analysis/bands` in its own move commit (T19). The app-side files (`src/common/settings`, `workingfolder` and the rest, `src/model/`, `devicemodel`, `channelmodel`) stay in `src/` until the app takes them over in Phase 3.*

| Engine directory | From OSM | Notes |
|---|---|---|
| `engine/math/` | `src/math/` (34 files), `src/armmath.h` | Pure C++ apart from `QtMath`. `WindowFunction` is a QObject (signals only). Covered by tests-ci. |
| `engine/container/` | `src/container/` | `array`, `circular`, `fifo`. |
| `engine/abstract/` | `src/abstract/` | `Data`, `LevelsData`, `Source`. `Source` keeps `QColor`. |
| `engine/shared/` | `src/shared/` | `Shared::Source` (a `std::shared_ptr` with a `Q_GADGET` face). The gadget part only served QML; keep the smart pointer, drop `Q_GADGET` once the remote code no longer needs it (v1.1). |
| `engine/meta/` | `src/meta/` | Parameter sets for each source type, without `<QtQml>`. |
| `engine/source/` | `src/source/`, `src/sourcelist.*`, `src/inputdevice.*`, `src/targettrace.*` | Measurement, Stored, Union, StandardLine, FilterSource, Windowing, Group, Equalizer, SourceList, TargetTrace (data only). |
| `engine/generator/` | `src/generator/` | All signal types and `GeneratorThread`, without the QML channel model. |
| `engine/audio/` | `src/audio/` minus `devicemodel.*` | `Client`, plugins: CoreAudio, WASAPI, ALSA, ASIO (Windows, optional at build time). The iOS `audiosession.mm` is dropped. |
| `engine/remote/` | `src/remote/` | Kept and compiled. Not exposed in the v1 interface (v1.1: iOS companion app). |
| (file input and output) | `sourcelist.cpp`, `src/common/wavfile.*`, `stored.cpp` | Planned as `engine/io/`, not made: the code stayed where OSM has it, as moving it would change no behaviour. Import: `SourceList::readTransfer()`, `readImpulse()` and `readWav()` (OSM's import code, split from adding the snapshot in Phase 4); exports: `Stored::save*()`; WAV: `engine/common/wavfile.*`. What the app checks before and after reading a file is in `app/persistence/importfile` and `ImportExportViewModel` (DESIGN.md D70); `.osm` files in `app/persistence/osmfile` (D67). |
| `engine/analysis/` | `src/chart/frequencybasedserieshelper.*`, the level logic of `src/chart/meterplot.*` and `levelobject.*`, and the per-point expressions of the impulse and step renderers | Fractional-octave banding and band values (`bands`, `bandlevels`), meter value selection (RMS, peak, crest, THD+N, Leq and so on; `levels`), and the impulse and step-response curves (`timecurves`, Phase 2: OSM's `ImpulseSeriesRenderer` and `StepSeriesRenderer` expressions, checked against copies of their loops in `tests/tst_timecurves`). Today this logic sits in the chart folder although it is computation (see T19, T20). |
| `engine/context/` | new | `engine::Context`: owns `audio::Client`, `GeneratorThread`, `SourceList`; creates Measurements with those injected; collects the engine's messages. |
| `engine/monitor/` | new | `InputMonitor`: opens an input device and meters every channel (peak, RMS, clip latch) for the Setup assistant and the status bar. Uses `math::Meter`; no new math. |

Moved to the app layer: `src/model/*`, `src/audio/devicemodel.*`, `src/generator/channelmodel.*`, `src/common/{appearance,autosaver,recentfilesmodel,settings}.*`, `src/chart/*` (rewritten), `src/main.cpp`.

Dropped: `src/filesystem/*` (a QQuickItem file dialog for iOS; Qt Quick Dialogs replace it), `src/chart/metal/*`, `src/chart/opengl/*`, `src/audio/plugins/audiosession.*` (iOS), and the `qml/` folder (kept in history as the parity reference).

Phase 4 deleted what was left of `src/` and `qml/` after the parity review (PLAN.md §4.1 step 8), with the files only they used: `qml.qrc`, `images.qrc` and `icons/` (OSM's logo, App Store, QR code and donation images), `fonts/` (Roboto and the `osm.ttf` icon font, replaced by the platform font and Lucide, D12, D13), `shaders/` (the OpenGL renderers) and the old `.travis.yml`. Branch `tests-ci` and the history before that commit keep them. Phase 5 deleted OSM's packaging files (`Info.plist`, `info.entitlements`, `OpenSoundMeter.desktop`, `linuxdeployosm.sh`), replaced by `packaging/`. `audio/` stays until PLAN.md question 5 is answered.

`src/common/` splits:

| File | Goes to | Why |
|---|---|---|
| `logger.*` | engine (log categories); the message handler moves to the app | The engine logs with `qCDebug(category)`. Only the app installs a handler and chooses the log file. |
| `notifier.*` | `engine::Context` signal `message(title, text)` | Was a singleton registered with QML; removed (T22). |
| `profiler.*`, `atomic.h` | engine | Plain C++. |
| `wavfile.*` | engine (`engine/common/`) | Used by the WAV generator and import. |
| `workingfolder.*` | app | Includes `<QApplication>` (Widgets) only for `applicationName()`. |
| `settings.*` | app | QSettings wrapper with QML-invokable getters and `reactValue()`, which ties engine signals to QSettings keys. |
| `appearance.*`, `autosaver.*`, `recentfilesmodel.*` | app | `QWindow`, `QGuiApplication`, `QPalette`, `QML_ELEMENT`. |

## 3. Where engine and interface are tangled today

Each item says what is wrong, what the fix is, and which phase does it. "Phase" refers to `docs/PLAN.md`.

| # | Where | Tangle | Resolution | Phase |
|---|---|---|---|---|
| T1 | `src/main.cpp` | Registers 15 engine classes with QML (`qmlRegisterType<Measurement>`, `Union`, `Stored`, `StandardLine`, `Settings`, `Source::Group`, `Chart::VariableChart`, `MeterPlot`, …) and sets 10 context properties, 9 of them engine or settings objects (`sourceList`, `generatorModel`, `targetTraceModel`, `remoteServer`, …). | The app's `main.cpp` registers only view models and chart items. Engine objects are created by `engine::Context`. | 3 |
| T2 | `src/meta/metameasurement.h`, `metawindowing.h`, `metafilter.h` and `src/source/filtersource.h`, `sourcewindowing.h` | Include `<QtQml>`. `filtersource.h` and `sourcewindowing.h` carry `QML_ELEMENT`. | Remove the include and the macro. The classes keep `Q_GADGET` / `Q_OBJECT` and `Q_ENUM`, which need only QtCore. *Done.* | 1 |
| T3 | `src/meta/*` `getAvailableModes()`, `getAvailableWindowTypes()`, `getAvailableInputFilters()`, `getAvailableTypes()`; `Generator::getAvailableTypes()`; `StandardLine::modes`; `LevelPlot/MeterPlot::available*` | Return `QVariant` lists of display strings, made for QML combo boxes. Display names ("Exponental", "Transfrom mode") are engine strings. | Engine exposes typed `std::vector<Enum>` (or the existing `std::map<Enum, QString>`). View models own user-facing labels and translations. *Moved to Phase 3* with the view models that use the lists, so the typed accessors match their needs (DESIGN D26). | 3 |
| T4 | Every `Q_PROPERTY` and `Q_INVOKABLE` on engine sources (`Measurement` alone declares 25 properties and 6 invokables on top of `Abstract::Source`'s 6 properties; `SourceList` has 29 invokables) | Engine classes are the QML API. QML calls `sourceList.addMeasurement()`, writes `dataObject.gain = …` and reads `dataObject.level` directly. | Keep the properties: the remote protocol depends on them (T15). QML uses view models instead (`TraceViewModel`, `MeasurementSettingsViewModel`, …). | 3 |
| T5 | `src/sourcelist.h` | UI state in the engine model: `selectedIndex`, `selected`, `highlightColor`, `check()`/`uncheck()`/`checked`, and the trace colour palette (`m_colors`, `nextColor()`). | Selection and multi-selection move to `TracesViewModel`. Colours: the app assigns colours from its colourblind-safe palette (DESIGN.md §9). The engine still stores each source's colour, because `.osm` files carry it. | 3 |
| T6 | `src/source/measurement.*` | The constructor reaches two singletons, `audio::Client::getInstance()` (via `defaultInputDeviceId`) and `GeneratorThread::getInstance()` (loopback samples). Each Measurement starts its own `QThread` + `QTimer` (80 ms). There is a dead `Settings *m_settings` (always `nullptr`, "TODO: clean and remove"). `#include "chart/type.h"` is unused. | Constructor takes `engine::Context &` (or the audio client and generator). The timer stays as is, so timing is identical. Drop the dead settings code and the chart include (*done*). A second constructor without the timer lets tests and the offline runner call `transform()` directly (PLAN.md §1.2, "offline runner"). *Done:* `Measurement(audio::Client &, GeneratorThread &, QObject *)`; `SourceList` makes Measurements through a factory the Context sets (a group's list loads them with the top list's). No timerless constructor: the offline runner's timer gate works without one (DESIGN D27). | 1 |
| T7 | `src/generator/generator.cpp`, `src/targettrace.cpp`, `src/remote/remoteclient.cpp` | Load and save their own QSettings keys through `Settings::reactValue()`. (`server.cpp` and `sourcelist.cpp` never did: the old QML sets the server's `active` and `generatorEnable`.) | They take initial values and emit change signals. `app/persistence/` saves and restores them. *Done:* the constructors take only a parent. Phase 3 must persist what the old app did: Generator `type`, `frequency`, `gain`, `deviceId`, `channels`, `evenPolarity`; TargetTrace `width`, `show`, `active`, `color`, `preset`, and `frequencyN`/`gainN` for each point on `changed`. `src/main.cpp`, which is no longer built, still shows the old calls. | 1 |
| T8 | `src/audio/devicemodel.*` | A `QAbstractListModel` registered with QML (`import Audio 1.0`). | `DeviceListViewModel` in the app. The engine keeps `Client::getDeviceList()` and the `deviceListChanged` signal. | 3 |
| T9 | `src/generator/channelmodel.*` | `QML_ELEMENT` list model of output channels. | App view model. | 3 |
| T10 | `src/model/sourcemodel.*`, `metertablemodel.*` | QML list models in `src/`. `MeterTableModel` creates `Chart::MeterPlot` objects (chart code) and stores its grid in `Settings`. | `TracesViewModel` and `SplViewModel` in the app. The meter value logic moves to `engine/analysis/` (T20). | 3–4 |
| T11 | `src/common/settings.*` | `Q_INVOKABLE` `getGroup()` / `value()` / `setValue()` let QML read and write any setting. | App-side settings service with typed accessors. QML gets only view-model properties. | 3 |
| T12 | `src/common/appearance.*` | Dark mode, "experiment functions", menu bar visibility, window visibility and cursor offset in one QObject that includes `QWindow`, `QGuiApplication` and `QPalette`. | `AppearanceViewModel` (theme, scale) and `WindowStateStore` in the app. "Experiment functions" is dropped (PARITY.md). | 3 |
| T13 | `src/common/autosaver.*`, `recentfilesmodel.*` | `QML_ELEMENT`; the autosaver runs its own thread and timer, and reloads the last file in its constructor. | App persistence. Autosave runs on the GUI thread through the engine's save function, which already locks the list. Crash recovery is offered with a prompt, not done silently. | 3 |
| T14 | `src/common/workingfolder.cpp` | `#include <QApplication>` (Widgets) for `applicationName()`. | Moves to the app; uses `QStandardPaths::AppDataLocation`. | 3 |
| T15 | `src/remote/server.cpp` | The network API is generated from Qt meta-object properties: the server walks `metaObject()->property(i)` of each source and the generator, sends every property on request, multicasts a change for those whose revision is not `NO_API_REVISION` (`REVISION 1`), and switches on `QVariant::Type` (deprecated in Qt 6). Renaming a `Q_PROPERTY` silently changes the protocol. | Keep property names and revisions frozen in v1. Port the `QVariant::Type` switch to `QMetaType::Type` (no behaviour change). Add a test that lists the published properties per class and compares with a committed file, so a rename fails CI. *Done:* `remote::propertyTypeId()` and `remote::isApiProperty()` (`remote/apiproperty.h`) keep Qt 5's meaning. The second was needed: Qt 6 encodes `REVISION 1` as `0xFF01`, so the old test `revision() != NO_API_REVISION` would have multicast a `changed` message for every measurement on each level update (every 80 ms). `tests/tst_remoteapi` compares 195 properties with `remoteapi.txt`; a Qt 5 build of the same test on `tests-ci` matches the same file. | 1 |
| T16 | `src/abstract/source.h`, `src/shared/source_shared.h`, `src/source/group.h`, `src/targettrace.h` | `QColor` in engine headers. | Allowed (`Qt6::Gui` for `QColor`). No change. | — |
| T17 | `src/filesystem/*` | A `QQuickItem` file dialog with iOS and Widgets backends. | Dropped. The app uses `QtQuick.Dialogs` `FileDialog`, which is native on all three desktops. | 3 |
| T18 | `src/chart/*` (51 files), `chart/opengl/*` (33), `chart/metal/*` (32) | Plots are `QQuickItem`s whose series render through `QQuickFramebufferObject` with raw OpenGL (Windows, Linux, and macOS by default) or a hand-written Metal path (`GRAPH_BACKEND=METAL`). `main.cpp` forces the OpenGL scene-graph backend. Axes, the cursor and the target trace use `QQuickPaintedItem` (QPainter). | Rewritten in `app/charts/` on the Qt 6 scene graph (section 5). Both renderer folders are deleted. No forced graphics API; Qt picks Metal, Direct3D 11/12 or Vulkan/OpenGL. | 2 |
| T19 | `src/chart/frequencybasedserieshelper.*` | The fractional-octave banding (which bins form each band) is computation, but lives in the chart folder. Each renderer then reduces each band itself (the #134 sum). | Move the banding to `engine/analysis/bands.*` unchanged (it is covered by `tst_ppobands`). Add `bandLevels(source, ppo, quantity)`, which returns `{start, end, value}` per band, so the charts draw from one function and the band reduction becomes testable. On `tests-ci` the reduction is the sum; the #134 fix (merged) makes the old renderers use the mean. *Moved* (file and class unchanged). `bandLevels()` comes with the charts in Phase 2, after `fixes` is merged, so it is written once, with the #134 mean (DESIGN D24). *Done:* `Analysis::bandLevels(source, ppo, quantity, bands)` keeps each renderer's per-bin and per-band expressions (`tests/tst_bandlevels`); the spline and the coherence fade stay in the charts. Two group-delay findings in those expressions are open (tests/README.md U14, U15). | 1 (move), 2 (`bandLevels`) |
| T20 | `src/chart/meterplot.*`, `levelobject.*` | Choosing a level from a source (RMS, peak, crest factor, THD+N, Leq, gain, delay, time) and its weighting and time constant is in a chart QObject, mixed with display strings and a timer. | The value selection moves to `engine/analysis/levels.*`. Formatting ("94.1 dB", "‑12.0 dBFS") goes to `SplViewModel`. *Engine side done:* `Analysis::currentLevel()`, `LeqMeter` and `PeakHold` keep OSM's expressions (`tests/tst_levels`). The view model calls `LeqMeter::addSecond()` once a second, as OSM's meter timer did. OSM labels THD+N and Delay "max" under peak hold but never holds them; v1 does not offer peak hold for those two. *View side done (Phase 4):* `SplViewModel` (DESIGN.md D68, `tests/tst_spl`). `LeqMeter` cannot be copied or moved, since `math::Leq`'s integration tree points into its own storage; each tile keeps its own on the heap. | 1 (engine), 4 (view) |
| T21 | `src/chart/type.h` | The chart type enum is included by `measurement.h`. | Stays in the app. Remove the include from the engine. *Done.* | 1 |
| T22 | `src/common/notifier.*` | Singleton (`Notifier::getInstance()`) registered with QML, used by the engine to show messages. | `engine::Context::message(title, text)` signal; the app shows a banner. *Done:* sources emit `Abstract::Source::message`, the generator `GeneratorThread::message`; `SourceList` forwards its sources' (a group forwards its list's), and the Context collects both. No level argument: OSM's messages had none. | 1 |
| T23 | `src/audio/client.*` | Singleton (`QSharedPointer<Client> getInstance()`). | Owned by `engine::Context`. The plugin list and the device-change signals stay the same. *Done:* `Client(QObject *parent)` is public; `getInstance()` and the static `defaultInputDeviceId()`/`defaultOutputDeviceId()` are gone. | 1 |
| T24 | `src/generator/generatorthread.*` | Singleton, used by `Measurement` for the loopback reference ("Loop" channel). | Owned by `engine::Context`, injected into Measurements. *Done:* `GeneratorThread(audio::Client &, QObject *)`, owned by `Generator`, which the Context owns; `Generator::thread()` hands it to Measurements. `TargetTrace`'s singleton is gone too; the Context owns one. | 1 |
| T25 | `src/audio/*` | The audio API has no way to choose a sample rate (it uses each device's default format) and no way to report the buffer size. The Setup assistant and status bar need both. | **Done (Phase 3).** `DeviceInfo::sampleRates()` lists the rates a device offers (empty where the backend cannot tell; `Client::sampleRates()` then returns the current rate alone). `Plugin::canSetSampleRate(id)` and `setSampleRate(id, rate)` change the rate for streams opened afterwards; an open stream keeps its rate, so the app reopens its measurements. `Stream::bufferSize()` reports the device's period in frames, 0 if unknown, for display only. Per backend: CoreAudio sets the nominal rate (`kAudioDevicePropertyNominalSampleRate`) and reads the I/O buffer size; ASIO checks each rate with `ASIOCanSampleRate` and sets it with `ASIOSetSampleRate`, and reports its buffer; ALSA tests the standard rates with `snd_pcm_hw_params_test_rate`, keeps the chosen one for the next open, and reports its period; WASAPI in shared mode reports its period only, because Windows sets the rate (DESIGN.md §6 step ①). The simulated interface offers 44.1, 48 and 96 kHz (`tst_inputmonitor`). CoreAudio, WASAPI and ASIO compile only on CI. Audio I/O, not measurement math. | 3 |
| T26 | `OpenSoundMeter.pro` | One qmake project builds everything. It needs `quick`, `quickcontrols2`, `qml` for the engine sources, enables ASIO when `../asiosdk` exists, and runs `linuxdeployosm.sh` (AppImage) as a post-link step of every Linux release build. | CMake: `engine` (static library), `app`, `tests`, `tools/offline-runner`, and a `packaging` stage that only CI runs (PLAN Phase 5). *Engine, tests and runner done; qmake projects removed (they remain on `tests-ci`).* | 1 |
| T27 | `src/source/measurement.cpp`, `stored.cpp`, `src/math/meter.cpp` | User-facing labels are compiled into the engine ("Measurement" default name, meter time names "Fast"/"Slow", Leq names "  1 min", window names). | Stay for `.osm` compatibility where they are saved (names, mode strings). New display text comes from view models. | 3 |

Not a tangle, but the ports have to handle it:

* **The meters' Fast and Slow are rectangular windows** of 125 ms and 1 s (see `tests/tst_meter`), not the exponential time weightings of IEC 61672. The SPL view must not claim IEC "F" or "S". It shows "Fast (125 ms average)" and "Slow (1 s average)". Changing the meter would be a math change, so it is not part of the port.
* **The two-generation threading model stays:**
  * audio callbacks (CoreAudio/WASAPI/ALSA/ASIO threads) write into each Measurement's circular buffers;
  * each Measurement computes on its own timer thread every 80 ms;
  * charts read under each source's `Data` mutex on the render thread.

  The port changes none of this. Phase 2 measured the render thread's lock hold times with four FFT-16384 measurements (PLAN.md §2.4): 99th percentile 0.3 ms in every run, maximum under 1 ms unless the CPU is oversubscribed. No double buffering for now; the full app re-measures in Phase 3.

## 4. Engine API sketch

The interface between `engine/` and `app/`. Phase 1 built the members without a phase note (`engine/context/context.h`); the others are added in the phase named.

```cpp
namespace engine {

class Context : public QObject {           // one per app (and per test)
    Q_OBJECT
public:
    explicit Context(QObject *parent = nullptr);
    audio::Client      &audio();
    Generator          &generator();         // generator().thread() for Measurements
    std::shared_ptr<SourceList> sources() const;
    TargetTrace        &targetTrace();
    std::shared_ptr<Measurement> createMeasurement();
    InputMonitor       &inputMonitor();      // Phase 3

    Shared::Source addMeasurement(const MeasurementConfig &);   // Phase 3
    Shared::Source store(const Shared::Source &);   // snapshot, Phase 4
    io::LoadResult load(const QString &path);       // .osm and own format, Phase 4
    io::SaveResult save(const QString &path, const QJsonObject &appState);   // Phase 4
signals:
    void message(QString title, QString text);
};

struct MeasurementConfig {                  // plain values, no QSettings
    audio::DeviceInfo::Id device;
    unsigned measurementChannel, referenceChannel;   // reference may be "Loop"
    Meta::Measurement::Mode mode;                    // FFT size or LTW
    WindowFunction::Type window;
    Meta::Measurement::AverageType averageType;
    unsigned fifoDepth;  Filter::Frequency lpf;
    int delaySamples;  float gainDb;  bool polarity;
};

} // namespace engine
```

The app keeps `Shared::Source` handles for chart drawing, and talks to sources through their existing setters on the GUI thread, as OSM does today.

## 5. Charts on the Qt Quick scene graph

The charts are drawn by `QQuickItem::updatePaintNode()`, which runs on the render thread while the GUI thread is blocked. That is the same synchronisation point the OSM renderers use today. They live in `app/charts/` (QML module `App.Charts`); the QML around them (frames, labels, crosshair, pointer handling) is in `app/ui/charts/` (`App.Ui`).

| Item | Draws | Nodes |
|---|---|---|
| `FrequencyPlot` (`FrequencyPlotItem`) | magnitude, phase, coherence, group delay, RTA line or bars, for all its traces | one `QSGGeometryNode` per trace (`TraceNode`): a triangle strip, or triangles for RTA bars |
| `TimePlot` (`TimePlotItem`) | impulse, step response, level over time | as above |
| `Spectrogram` (`SpectrogramItem`) and `ColorBar` | one trace's level history; the inferno scale | two `QSGSimpleTextureNode`s on one `RowTexture` (a `QSGTexture` that uploads only the rows that changed, through `QRhi`), newest row at the top |
| `Grid` (`GridItem`) | grid lines and the dashed coherence-threshold marker | one `TraceNode`, 1 px quads snapped to device pixels |
| `ValuesTableModel` | the values table (DESIGN.md §17.4) | none: a table model for a QML `TableView` |
| `FrequencyAxis`, `ValueAxis` | the shared log frequency axis (range, zoom, pan, crosshair) and linear axes | none: `QObject`s the plots and QML share |
| `ChartTrace` | one trace as the plots see it: style, and the engine source it reads | none |

The data path, per frame and per trace:

1. A source's `readyRead` (from its own thread) reaches its `ChartTrace` through a queued connection and bumps the trace's revision on the GUI thread; the plots connected to it call `update()`.
2. In `updatePaintNode`, a plot reads a trace's source only when the revision or the plot's data settings changed: it locks the source, reduces it (`Analysis::bandLevels()` for the frequency plots, T19; `Analysis::impulseCurve()`/`stepCurve()` in `engine/analysis/timecurves` for the time plots; `Analysis::currentLevel()` for a level sample), unlocks, and keeps the result in the trace's node. `ChartStats` times each lock hold for `--benchmark`.
3. It rebuilds the trace's vertices when that data or the view changed (axes, size): `chartgeometry.h` maps values to pixels, draws OSM's spline through the bands (DESIGN.md D30) and the coherence fade, splits phase at its wraps, and builds the strip with mitred or bevelled joins (D35) and per-pixel-column decimation (D36). Colours are premultiplied per vertex (`QSGVertexColorMaterial`), so one material serves the fade.
4. The selected trace's node is drawn last (on top).

Rules:

* The items take `ChartTrace` objects from the view models; QML never sees a source (§1 rule 2).
* No allocation per frame once the buffers have grown: bands, points and vertices keep their capacity, and a node's vertex buffer only grows, its unused end repeating the last vertex (degenerate triangles). `tst_chartgeometry` checks this with a counting allocator.
* A node's geometry never has zero vertices: Qt Quick's renderer (6.12) left out a node that had none when it was first rendered, and did not draw it once vertices came (`TraceNode::MINIMUM_CAPACITY`; found by `tst_chartrender`).
* All frequency plots in a stack share one `FrequencyAxis`, so zoom and the crosshair stay in sync.
* Lines of every width are triangle strips: line widths above 1 px do not exist on Metal, Direct3D or Vulkan. Edges are smoothed by 4× MSAA on the window (D31).
* The charts need a GPU backend of Qt Quick; the software backend draws no geometry nodes (DESIGN.md D40).
* `RowTexture` uses `QRhi` directly (`<rhi/qrhi.h>`, Qt's semi-public RHI API), so `app_charts` links `Qt6::GuiPrivate`. It ties the build to the Qt minor version, which the pinned Qt 6.12 already does.

## 6. Session files

### OSM 1.5.x `.osm` (read; written by Export)

These are UTF-8 JSON files, written compact. Three top-level shapes are accepted by `SourceList::load()`.

**1. Session**

```json
{ "type": "sourcelsist",                     // sic: misspelt in every OSM file
  "selected": 0,
  "list": [ { "type": "Measurement", "data": { … } }, … ] }
```

**2. One snapshot:** `{ "type": "stored", "data": { … } }`

**3. One equaliser:** `{ "type": "Equalizer", "data": { … } }`

Item types in `list` are: `Measurement`, `Stored`, `Union`, `StandardLine`, `Filter`, `Windowing`, `Group` (a nested `list`) and `Equalizer`. Unknown types are skipped.

Every item has the keys of `Abstract::Source::toJSON()`:

* `uuid`
* `active`
* `name`
* `sampleRate`
* `color`, as `{red, green, blue, alpha}`

| Item type | Further keys |
|---|---|
| Measurement | `mode`, `average`, `averageType`, `filtersFrequency`, `window.type`, `delay` (samples), `gain`, `offset`, `polarity`, `dataChanel`, `referenceChanel`, `deviceName`, `inputFilters`, `calibration` (`{enabled, list: [[frequency, gain, phase], …]}`) |
| Stored | `notes`, `polarity`, `inverse`, `icoherence`, `delay`, `gain`, plus the data itself:<br>`ftdata`: one `[frequency, module, magnitude, phase (rad), coherence, peakSquared, meanSquared]` per bin<br>`impulse`: one `[time ms, value]` per sample |
| Union | `operation`, `type`, `count`, `sources` (UUIDs), `autoName` |
| Filter | `type`, `mode`, `order`, `cornerFrequency`, `q`, `gain`, `delay`, `polarity` |
| Windowing | `source`, `domain`, `mode`, `windowFunctionType`, `wide`, `offset`, `minFrequency`, `maxFrequency` |
| StandardLine | `mode`, `loudness` |
| Equalizer | `mode`, `list` (of Filter items) |

The engine's existing `fromJSON()` code reads these. v1 loads every type, including those the v1 interface cannot edit yet (PARITY.md), so nothing is lost when a file is opened and saved again.

The app, not the engine, handles two things (`app/persistence/osmfile.*`, D67):

* **Groups.** The app takes each `Group` apart before the engine sees the session: its members join the top-level list in its place, and the group keeps its own keys and its members' UUIDs aside (`OsmFile::flatten`). Saving, in either format, puts the members still there back (`OsmFile::regroup`). The engine's `Group` and its nested `SourceList` stay as they are, unused by v1.
* **Values the engine trusts.** `fromJSON()` reads numbers and arrays without checking them, and some values crash it or make it allocate gigabytes. `OsmFile::check` refuses a file before anything is loaded if it holds one: an enum number its enum does not declare; a measurement delay beyond ±96 000 samples; a sample rate outside 1 to 768 000; a Union count outside 2 to 10; a filter order outside 1 to 10; a calibration row of fewer than three values, or an impulse row of fewer than two. Each was found by fuzzing the fixtures under ASan and UBSan.

### Own format

* The extension is `.rigtune` (`APP_ID`, DESIGN.md D77). The file is JSON:

```json
{ "format": "<APP_ID>.session", "version": 1,
  "engine": { "type": "sourcelsist", "selected": 0, "list": [ … ] },
  "app":    { "layout": …, "traces": [ { "uuid": …, "visible": true, "order": 0 } ],
              "plots": …, "presets": … } }
```

* `engine` is exactly the OSM session object. Old and new code therefore share one reader and writer for measurement data, and a user can extract a `.osm` file from a session.
* `app` holds interface state only. Readers ignore unknown keys. `version` increases on incompatible changes.

Tests (`tst_osmfiles`): round-trip every item type; load the `.osm` fixtures saved by OSM 1.5.2 (`tests/fixtures/osm-1.5.2/`, made in Phase 1 with the Qt 5 build) and compare the data arrays exactly. A snapshot's phase is kept as a complex number and saved as its angle, so a load-and-save can move a phase value by an ulp or two, again on every cycle (U20, tests/README.md); OSM 1.5.2 does this itself, and `roundtrip.json` there records which values. "Exactly" means: equal to the engine's own conversion, and on Linux to what OSM 1.5.2 gives back.

## 7. Build

* **CMake ≥ 3.24 and Qt 6.12** (Core, Gui, Network, Quick, QuickControls2, Qml, QuickDialogs2, Test). C++17 everywhere; C++20 is allowed in the app if Qt 6.12's minimum toolchains accept it (check in Phase 1).
* **Targets:**
  * `engine`: the engine as a whole. It is the static libraries `engine_core` (everything but the audio client) and `engine_audio` (`audio::Client` and the platform backends), linked as one group because they call each other. The offline runner links `engine_core` with its own fake client;
  * `app`: the executable, with `qt_add_qml_module` for `app/ui` and QML ahead-of-time compilation (`qmlcachegen`) for the startup target;
  * `app_charts` (QML module `App.Charts`, `app/charts/`), `app_viewmodels` (`App.ViewModels`, `app/viewmodels/`) and `app_ui` (`App.Ui`, `app/ui/`): static libraries with their QML plugins (Phases 2 and 3). `qt_standard_project_setup(REQUIRES 6.12)` sets the QML policies, and `QT_QML_OUTPUT_DIRECTORY` puts every module's `qmldir` under `build/qml/` by its URI, so `qmllint` (`ninja app_ui_qmllint`) resolves the `App.*` imports;
  * `app_style` (`App.Style`, `app/ui/style/`): the app's Qt Quick Controls style, Fusion with five controls' outlines changed (DESIGN.md D71); `main.cpp` and `tst_setupflow` select it with `QQuickStyle::setStyle("App.Style")`;
  * `app_services` (`app/persistence/`, `app/platform/`): settings, session files, presets, CPU use; Qt Core only;
  * `app_benchmark` (`app/benchmark/`): the `--benchmark` probe of PLAN §2.4, for the app and the gallery;
  * `offline-runner`: a CLI that feeds WAV files through a Measurement (Phase 1);
  * `chart-gallery` (`tools/chart-gallery/`, QML module `App.Gallery` in `app/ui/gallery/`): every plot with synthetic data, a live stress page, `--screenshot` and `--benchmark` (Phase 2, PLAN §2.2). Not shipped;
  * QML names: a QML type must not share a name with one in `QtQuick` or `QtQuick.Controls` that the same file imports (the grid item is `PlotGrid`, not `Grid`), and no `id` may shadow a property of its own type (`slot`, `palette`, `state`, `model`…): `qmllint` reports both. Lucide's SVGs draw with `currentColor`, so they are tinted with `IconImage` in one component, `Icon` (DESIGN.md D56);
  * one test executable per area, as today, run by `ctest`.
* **Options:**
  * `APP_BUILD_UI` (on by default): the app's QML modules, their tests and the gallery. Off, only the engine, its tests and the offline runner build, without Qt Quick;
  * `APP_BUILD_TOOLS` (on by default): the offline runner, and the gallery when `APP_BUILD_UI` is on;
  * `APP_ENABLE_ASIO` (Windows; on by default; compiles the SDK files in `third_party/asiosdk/`);
  * `APP_SANITIZE=address;undefined | thread`.
* **No new compiler warnings.** CI builds with `-Wall -Wextra` (GCC/Clang) and `/W4` (MSVC). `cmake/warnings-baseline.txt` records, per compiler and file, how many warnings the inherited code has (for example `windowfunction.cpp:94`, `sinburst.cpp:52`, `metafilter.cpp` maybe-uninitialized, `fouriertransform.h:135`). `cmake/check_warnings.py` reads a full build log and fails if a file has more warnings than its line allows; a file that is not listed allows none, so new files in `engine/` are held to zero although they share a target with inherited code.
* **Engine dependencies.** `engine/CMakeLists.txt` stops the configure step if `engine_core` or `engine_audio` links a Qt module other than Core, Gui and Network, and `cmake/check_engine_sources.sh` (run in CI) fails on a Qt Quick, QML or Widgets include or a QML registration under `engine/`.
* **Packaging** (dmg, Inno Setup, portable zip, AppImage) runs only in the release workflow (`.github/workflows/release.yml`), never in a normal build: `packaging/<platform>/package.sh` on a built Release folder, after `cmake --install` (`packaging/README.md`, DESIGN.md D81). OSM's post-link AppImage step is gone.

## 8. Audio backends

| Platform | Backend | Status |
|---|---|---|
| macOS (universal) | CoreAudio (`src/audio/plugins/coreaudio.cpp`) | Kept. Needs the sample-rate and buffer-size additions (T25). |
| Windows | WASAPI shared mode (`wasapi.cpp`) | Kept. In shared mode the sample rate is the Windows mix format; the app shows it and explains how to change it. |
| Windows | ASIO (`asioplugin.cpp`, already in OSM, built only when `../asiosdk` exists) | Enabled with Steinberg's ASIO SDK **2.3.5**, used under its GPLv3 option. Downloaded with your approval on 2026-12-20 from `https://www.steinberg.net/asiosdk` (→ `download.steinberg.net/sdk_downloads/ASIO-SDK_2.3.5_2026-12-10.zip`, SHA-256 `ef5c3d2d6ce0ee83adfd90dad9fc1c77a7e0e82e46218312ff610919503d8da6`). The files the build needs are committed unchanged in `third_party/asiosdk/` (PLAN.md open question 6). See "ASIO SDK" below. |
| Linux | ALSA (`alsa.cpp`) | Kept. PipeWire and JACK are v1.1. PipeWire's ALSA compatibility layer works meanwhile. |
| all | Simulated interface (`engine/audio/plugins/simulated.*`, new) | For tests, the chart gallery and `--benchmark` only: they add it with `Client::addPlugin()`, and the app never does, so it never appears in its device list (PLAN §2.2). Inputs only: a pink-noise reference and four "mics", each the reference through a known delay, filter and gain plus independent pink noise, deterministic for a seed on every platform. Each opened stream writes 256-frame blocks from its own thread, paced by the clock; it catches up after a delay of up to 500 ms and counts longer stalls (`stalls()`), so the tests and `--benchmark` can tell whether the input was real time (`tests/tst_simulated`). |

**Shutdown.** Every backend deletes a closed stream with `deleteLater()`, which only the event loop carries out. `QCoreApplication::exec()` still deletes those after `aboutToQuit`, so the app stops its measurements in `aboutToQuit`; a stream closed once `exec()` has returned is never deleted (found by LeakSanitizer in the chart gallery, which does the same).

### ASIO SDK

What the SDK 2.3.5 package says, read on 2026-12-20:

* **Licence.** `LICENSE.txt` offers the SDK under the proprietary Steinberg ASIO License *or* under GPL version 3. We use the GPLv3 option, which needs no signed agreement. The proprietary option's restrictions (no redistribution of the SDK, a signed agreement before publishing) do not apply to the GPLv3 route.
* **Licence per file.** Only these SDK files are compiled; they are the ones OSM's ASIO plugin already uses. They are committed unchanged in `third_party/asiosdk/` with the SDK's `LICENSE.txt`, the logo artwork, a `SHA256SUMS` file and a README covering where they came from:

| Files | Licence in the file |
|---|---|
| `common/asio.h`, `common/asio.cpp`, `common/asiosys.h`, `common/asiodrvr.h`, `common/iasiodrv.h` | "subject to the license terms in the LICENSE file": the dual licence, used under GPLv3 |
| `host/asiodrivers.h`, `host/asiodrivers.cpp`, `host/ginclude.h`, `host/pc/asiolist.h`, `host/pc/asiolist.cpp` | Steinberg's BSD-3-clause-style licence (keep the copyright notice and disclaimer, including in binary documentation; no endorsement) |

  Not used: the Microsoft COM sample helpers in `common/` (`combase.*`, `dllentry.cpp`, `wxdebug.h`; driver-side only), the sample driver and the sample host.
* **Trademark.** Under GPLv3, using the "ASIO" name or logo is optional. If used, it must follow the *Steinberg ASIO Usage Guidelines* (version 2.3.5). Your brief says to follow them, so v1 does:
  * The ASIO Compatible logo, from the SDK's artwork and unaltered, appears:
    * in the About box of builds that include ASIO;
    * next to every control that enables or configures ASIO (Setup step ①, Preferences ▸ Audio). The guidelines ask for this when ASIO is turned on manually rather than by default.
  * The first use of "ASIO" in any product material is written "ASIO®".
  * "ASIO is a registered trademark of Steinberg Media Technologies GmbH." appears in the credits (About ▸ Third-party notices) and in the documentation (README, release notes, any manual). Documentation and web pages that mention ASIO also show the logo, or the attribution where there is no room.
  * "ASIO" is never part of the product name or logo.
  * The details are in DESIGN.md §16.1 and §6.1, and PLAN.md Phase 5.
* **Build.** SDK 2.3.5 includes its own headers by paths relative to the SDK root (`"host/asiodrivers.h"`, `"common/iasiodrv.h"`). The build therefore adds the SDK root to the include path. OSM's qmake setup, which adds only `common`, `host` and `host/pc`, would not compile against 2.3.5.
  * The package also has a `CMakeLists.txt` (target `asiocommon`). We compile the ten files above ourselves instead, so only those files enter the build.
  * The three SDK sources form a static library of their own, `asiosdk`, that does not link Qt. Qt's CMake defines `UNICODE` for every target that links Qt, and `host/pc/asiolist.cpp` passes `char` strings to the generic Windows calls (`RegOpenKey`, `RegQueryValueEx`, `CharLowerBuff`), which then do not compile. The SDK headers use `char` and `int32_t` only, so the plugin, which is built with `UNICODE`, sees the same types. This was found when CI first built on Windows.
  * ASIO allows one driver per process, because its callbacks carry no context, and the plugin stops the program (`qFatal`) if a second is made. OSM had one audio client, a singleton; here every `engine::Context` has its own (point 5 of §1). So only the first `audio::Client` in a process gets the ASIO plugin (`ASIOPlugin::exists()`), and a later one, while the first lives, goes without. The app has one Context; `tst_context` and `tst_setupflow` hold several at once, and stopped on Windows until this was found by CI.
  * SDK 2.3.5 defines `ASIOInt32` as `int32_t`; older SDKs, which OSM was built against, used `long`. The plugin uses `ASIOInt32` for counts, buffer sizes and the callback signatures. Both are 32 bits on Windows, so nothing changes at run time.
  * Steinberg lists Windows 10 (x86, x86-64) and Windows 11 (x86-64, arm64) as supported.

## 9. Branding and licence

* The app stays **GPL-3.0** (`LICENSE` unchanged; each new file gets the GPL-3.0 header with your copyright line).
* The About screen says "Based on Open Sound Meter by Pavel Smokotnin" and links to `https://github.com/psmokotnin/osm`. The OSM name and logo appear nowhere else.
* **Places that carried the OSM name or logo**, all replaced (the last ones, the packaging files, in Phase 5 by `packaging/`; DESIGN.md D77–D79):
  * the window title;
  * `QCoreApplication` application name, organisation and domain (they also decide where settings live: new settings, no migration);
  * `Info.plist` and the bundle ID;
  * `OpenSoundMeter.desktop`, the icons (`icons/*`), `images.qrc` (logo, App Store and QR images, `pp.jpg`);
  * file-dialog filters ("Open Sound Meter (*.osm)" becomes "Session files (*.osm)");
  * the update checker (calls `api.opensoundmeter.com`, dropped);
  * `linuxdeployosm.sh`.
* **Bundled assets to review before shipping:**

| Asset | Licence | Plan |
|---|---|---|
| `fonts/Roboto` | Apache-2.0 | GPL-3.0 compatible, but no longer needed: v1 uses the platform UI font (DESIGN.md D13). Deleted in Phase 4. |
| `fonts/osm.ttf` | A Fontello build; the source icon sets are not recorded, so the licence is unknown | Replaced with a permissively licensed SVG icon set (DESIGN.md §10). Deleted in Phase 4. |
| `audio/Music-Noise_*.wav` | Not stated in the repository | Ask the upstream author, or leave Music-Noise out. |
| `src/generator/mnoise.*`, `audio/m-noise_eula_b.pdf` | Meyer Sound M-Noise™ EULA. Compiled in OSM, but not offered in its generator list. | Leave out of the build. |
| ASIO SDK 2.3.5 (Windows builds) | Used under its GPLv3 option; `host/` files under Steinberg's BSD-style licence | Attribution and logo as in "ASIO SDK" above. |
| `docs/` (Jekyll site for opensoundmeter.com, with `CNAME`) | OSM website | Deleted on `v2` in Phase 5 (PLAN.md questions 3 and 24); `docs/` now holds only the planning documents. |
| `app/charts/inferno.h` (Phase 2) | CC0-1.0 | The 256 entries of matplotlib's "inferno" colour map by Nathaniel J. Smith and Stefan van der Walt, generated from `colormaps.py` of github.com/BIDS/colormap (commit `bc549477db0c12b54a5928087552ad2cf274980f`); the header says so. |
