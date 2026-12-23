// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The Phase 3 view models (app/viewmodels) over a real engine and the
 *  simulated audio interface with its loopback (SimulatedPlugin): the
 *  Traces panel's rules (DESIGN.md §5.6, §9.2, D44–D46), sessions and
 *  recovery (§3, §15), commands (§4, §11, §12), the status bar (§5.8, D47),
 *  Find delay (§5.7, D45) and the Setup assistant (§6).
 *
 *  Most checks are exact: they compare names, rows, slots and states.
 *  The real-time tests read levels and delays from the simulated
 *  interface; each states its tolerance where it is checked.
 *
 *  The simulated interface: input 0 carries what output 1 plays (a
 *  loopback cable), inputs 1-4 are mics that hear it through their delay
 *  and filter, plus their own pink noise (SimulatedPlugin). Generator
 *  levels are peak ceilings (D43): pink noise at level L reads about
 *  L - 15.8 dBFS on the slow (1 s RMS) meter and L - 4 dBFS peak.
 */
#include <cmath>
#include <limits>
#include <memory>

#include <QAccessibilityHints>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QtTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "generator/generator.h"
#include "namedplugin.h"
#include "monitor/inputmonitor.h"
#include "analysis/bandlevels.h"
#include "math/bessellpf.h"
#include "source/measurement.h"
#include "source/stored.h"
#include "source/union.h"

#include "persistence/presetstore.h"
#include "persistence/settings.h"
#include "viewmodels/appearanceviewmodel.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/bannerviewmodel.h"
#include "viewmodels/commandregistry.h"
#include "viewmodels/compareviewmodel.h"
#include "viewmodels/format.h"
#include "viewmodels/generatorviewmodel.h"
#include "viewmodels/layoutviewmodel.h"
#include "viewmodels/sessionviewmodel.h"
#include "viewmodels/setupviewmodel.h"
#include "viewmodels/statusviewmodel.h"
#include "viewmodels/traceviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/wavelengthviewmodel.h"

using audio::SimulatedPlugin;
using audio::SimulatedSignal;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;
const QString MINUS = QStringLiteral("\u2212");

std::unique_ptr<AppViewModel> makeApp(const QString &folder, std::vector<SimulatedSignal::Mic> mics = {},
                                      QSharedPointer<SimulatedPlugin> *simulated = nullptr)
{
    AppViewModel::Options options;
    options.settingsPath = QDir(folder).filePath(QStringLiteral("settings.ini"));
    options.dataFolder = QDir(folder).filePath(QStringLiteral("data"));
    auto app = std::make_unique<AppViewModel>(options);
    auto plugin = QSharedPointer<SimulatedPlugin>::create(std::move(mics), 48000, 1, /*loopback*/ true);
    app->context().audio().addPlugin(plugin);
    if (simulated) {
        *simulated = plugin;
    }
    return app;
}

// Mic 1 of the default set, without its filter: the delayed reference plus
// pink noise at -60 dBFS RMS, so levels follow from the generator's alone.
std::vector<SimulatedSignal::Mic> plainMic()
{
    return {{"Plain mic", 48, 1, 0.01, {}}};
}

// A computer's own audio, as CoreAudio or WASAPI shows it: a microphone,
// and speakers that are the system's default output.
class BuiltInPlugin : public SimulatedPlugin
{
public:
    static inline const QString MIC = QStringLiteral("builtin-mic");
    static inline const QString SPEAKERS = QStringLiteral("builtin-speakers");

    QString name() const override
    {
        return QStringLiteral("Built-in");
    }
    audio::DeviceInfo::List getDeviceInfoList() const override
    {
        audio::DeviceInfo mic(MIC, name());
        mic.setName(QStringLiteral("Built-in microphone"));
        mic.setInputChannels({QStringLiteral("1")});
        mic.setDefaultSampleRate(48000);
        audio::DeviceInfo speakers(SPEAKERS, name());
        speakers.setName(QStringLiteral("Built-in speakers"));
        speakers.setOutputChannels({QStringLiteral("1"), QStringLiteral("2")});
        speakers.setDefaultSampleRate(48000);
        return {mic, speakers};
    }
    audio::DeviceInfo::Id defaultDeviceId(const Direction &mode) const override
    {
        return mode == Output ? SPEAKERS : MIC;
    }
};

MeasurementConfig config(unsigned int mic, int reference)
{
    MeasurementConfig config;
    config.deviceId = DEVICE;
    config.micChannel = mic;
    config.referenceChannel = reference;
    return config;
}

QVariant role(const TracesViewModel &traces, int row, int role)
{
    return traces.data(traces.index(row), role);
}

QString name(const TracesViewModel &traces, int row)
{
    return role(traces, row, TracesViewModel::NameRole).toString();
}

int slotOf(const TracesViewModel &traces, int row)
{
    return role(traces, row, TracesViewModel::SlotRole).toInt();
}

QString section(const TracesViewModel &traces, int row)
{
    return role(traces, row, TracesViewModel::SectionRole).toString();
}

QStringList names(const TracesViewModel &traces)
{
    QStringList list;
    for (int row = 0; row < traces.rowCount(); ++row) {
        list << name(traces, row);
    }
    return list;
}

QStringList chartNames(const QList<Charts::ChartTrace *> &charts)
{
    QStringList list;
    for (auto *chart : charts) {
        list << chart->source()->name();
    }
    return list;
}

bool containsCommand(const QVariantList &entries, const QString &id)
{
    return std::any_of(entries.cbegin(), entries.cend(), [&id](const QVariant &entry) {
        return entry.toMap().value("commandId").toString() == id;
    });
}

} // namespace

class TestViewModels : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // Traces panel
    void slotsFollowTheEntity();
    void themeRecoloursSlotsOnly();
    void focusRingFollowsTheInput();
    void sectionsAndOrder();
    void selectionModes();
    void averageAndDependents();
    void duplicateNames();
    void measuringAndPause();
    void deviceLostStopsMeasuring();
    void setupDrivers();
    void measurementSettings();
    void averagingSettleTimes();
    void playResetsWhichAverages();
    void sineOctaveSteps();
    void generatorSettingsReachTheEngine();

    // Compare
    void compareChoosesAAndB();
    void compareDimsAndHides();
    void compareDifference();

    // sessions
    void sessionRoundTrip();
    void restoreLastSession();
    void recoveryAfterACrash();
    void windowStateRoundTrip();

    // commands and status
    void commands();
    void shortcutSheetExportsAsPdf();
    void statusBar();
    void plotSummaryReadsThePlots();
    void metersReadClipping();
    void wavelengthCalculator();

    // real time
    void findDelayOnTheLoopback();
    void findDelayWithoutSignal();
    void playResetsAveragesAfterItsFade();
    void setupTuneSystem();
    void setupSignalFollowsTheInterface();
    void setupMeasureOnly();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppViewModel> m_app;
    QSharedPointer<SimulatedPlugin> m_plugin;
};

void TestViewModels::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_app = makeApp(m_dir->path(), {}, &m_plugin);
    QVERIFY(m_app->inputs()->indexOf(DEVICE) >= 0);
}

void TestViewModels::cleanup()
{
    m_app.reset();
    m_plugin.reset();
    m_dir.reset();
}

// §9.2: a new live trace takes the lowest slot no other live trace uses; a
// snapshot takes its source's; removing a trace repaints no other.
void TestViewModels::slotsFollowTheEntity()
{
    auto &traces = *m_app->traces();
    auto &appearance = *m_app->appearance();

    const int a = traces.addMeasurement(config(1, 0));
    const int b = traces.addMeasurement(config(2, 0));
    QCOMPARE(slotOf(traces, a), 0);
    QCOMPARE(slotOf(traces, b), 1);
    QCOMPARE(traces.source(a)->color(), appearance.slotColor(0));
    QCOMPARE(traces.source(b)->color(), appearance.slotColor(1));

    const int snapshot = traces.storeSnapshot(a);
    QCOMPARE(snapshot, 2);
    QCOMPARE(section(traces, snapshot), QString("snapshots"));
    QCOMPARE(slotOf(traces, snapshot), 0);
    QCOMPARE(traces.source(snapshot)->color(), appearance.slotColor(0));

    const auto bUuid = traces.source(b)->uuid();
    traces.remove({a});
    QCOMPARE(traces.rowCount(), 2);
    const int bRow = traces.rowOf(bUuid);
    QCOMPARE(slotOf(traces, bRow), 1);
    QCOMPARE(traces.source(bRow)->color(), appearance.slotColor(1));

    // The snapshot is in SNAPSHOTS, so slot 0 is free again for LIVE.
    const int c = traces.addMeasurement(config(3, 0));
    QCOMPARE(slotOf(traces, c), 0);
    QCOMPARE(section(traces, c), QString("live"));
}

void TestViewModels::themeRecoloursSlotsOnly()
{
    auto &traces = *m_app->traces();
    auto &appearance = *m_app->appearance();
    const int a = traces.addMeasurement(config(1, 0));
    const int b = traces.addMeasurement(config(2, 0));
    const QColor custom(12, 34, 56);
    traces.setCustomColor(b, custom);
    QCOMPARE(slotOf(traces, b), -1);

    appearance.setTheme(AppearanceViewModel::Light);
    QVERIFY(!appearance.dark());
    QCOMPARE(traces.source(a)->color(), AppearanceViewModel::slotColor(0, false));
    QCOMPARE(traces.source(b)->color(), custom);

    appearance.setTheme(AppearanceViewModel::Dark);
    QCOMPARE(traces.source(a)->color(), AppearanceViewModel::slotColor(0, true));

    // A colour from a file that matches a slot follows the theme (§9.2).
    QCOMPARE(AppearanceViewModel::slotOf(AppearanceViewModel::slotColor(5, false)), 5);
    QCOMPARE(AppearanceViewModel::slotOf(custom), -1);
}

// D44: Measurement in LIVE, snapshots in SNAPSHOTS; a move stays in its
// section; the plots draw the bottom row first; hidden traces are not
// drawn; RTA-only measurements are left out of the transfer plots.
void TestViewModels::sectionsAndOrder()
{
    auto &traces = *m_app->traces();
    const int a = traces.addMeasurement(config(1, 0));
    traces.rename(a, "A");
    const int b = traces.addMeasurement(config(2, 0));
    traces.rename(b, "B");
    const int s = traces.storeSnapshot(traces.rowOf(traces.source(a)->uuid()));
    traces.rename(s, "S");
    QCOMPARE(names(traces), (QStringList{"A", "B", "S"}));
    QCOMPARE(traces.liveCount(), 2);
    QCOMPARE(traces.snapshotCount(), 1);

    QVERIFY(!traces.move(0, 2));   // across sections
    QVERIFY(!traces.moveDown(1));  // B is last in LIVE
    QVERIFY(traces.moveUp(1));
    QCOMPARE(names(traces), (QStringList{"B", "A", "S"}));

    QCOMPARE(chartNames(traces.chartTraces()), (QStringList{"S", "A", "B"}));

    // A snapshot's visibility is its source's `active` (OSM files keep it).
    QSignalSpy charts(&traces, &TracesViewModel::chartTracesChanged);
    traces.setVisible(2, false);
    QVERIFY(!traces.source(2)->active());
    QVERIFY(charts.count() >= 1);
    QCOMPARE(chartNames(traces.chartTraces()), (QStringList{"A", "B"}));
    QCOMPARE(traces.hiddenCount(), 1);
    QVERIFY(!role(traces, 2, TracesViewModel::ListedRole).toBool());
    traces.setShowHidden(true);
    QVERIFY(role(traces, 2, TracesViewModel::ListedRole).toBool());
    traces.setShowHidden(false);

    traces.setRtaOnly(1, true);   // A
    QCOMPARE(chartNames(traces.transferTraces()), (QStringList{"B"}));
    QCOMPARE(chartNames(traces.chartTraces()), (QStringList{"A", "B"}));
    // An RTA-only measurement shows its mic input only on the meters.
    QCOMPARE(traces.liveChannels(DEVICE), (QList<int>{0, 1, 2}));
    traces.setRtaOnly(0, true);   // B too: no reference input left
    QCOMPARE(traces.liveChannels(DEVICE), (QList<int>{1, 2}));
}

void TestViewModels::selectionModes()
{
    auto &traces = *m_app->traces();
    for (unsigned int mic = 1; mic <= 4; ++mic) {
        traces.addMeasurement(config(mic, 0));
    }
    // The first trace is selected as it arrives.
    QCOMPARE(traces.selectedRows(), (QList<int>{0}));
    QCOMPARE(traces.currentIndex(), 0);

    traces.select(2, TracesViewModel::Toggle);
    QCOMPARE(traces.selectedRows(), (QList<int>{0, 2}));
    QCOMPARE(traces.currentIndex(), 2);
    traces.select(2, TracesViewModel::Toggle);
    QCOMPARE(traces.selectedRows(), (QList<int>{0}));
    QCOMPARE(traces.currentIndex(), 0);

    traces.select(1);
    traces.select(3, TracesViewModel::Range);
    QCOMPARE(traces.selectedRows(), (QList<int>{1, 2, 3}));
    QCOMPARE(traces.currentIndex(), 1);

    // A hidden trace cannot be selected, and Select all leaves it out.
    traces.setVisible(2, false);
    traces.select(2);
    QCOMPARE(traces.currentIndex(), 1);
    traces.selectAll();
    QCOMPARE(traces.selectedRows(), (QList<int>{0, 1, 3}));

    traces.select(1);
    traces.selectNext();
    QCOMPARE(traces.currentIndex(), 3);   // past the hidden one
    traces.selectPrevious();
    QCOMPARE(traces.currentIndex(), 1);

    // Deleting the current trace selects the next listed one, past the
    // hidden one; deleting the last selects the one before.
    traces.remove({1});
    QCOMPARE(traces.currentIndex(), 2);
    QCOMPARE(name(traces, 2), QString("Measurement 4"));
    QCOMPARE(traces.selectionCount(), 1);
    traces.remove({2});
    QCOMPARE(traces.currentIndex(), 0);
    QCOMPARE(traces.selectionCount(), 1);
    traces.clearSelection();
    QCOMPARE(traces.currentIndex(), -1);
    QCOMPARE(traces.selectionCount(), 0);
}

// D44, D45: an average of live traces is LIVE, of snapshots SNAPSHOTS; it
// takes a free slot; deleting an input deletes it too.
void TestViewModels::averageAndDependents()
{
    auto &traces = *m_app->traces();
    const int a = traces.addMeasurement(config(1, 0));
    traces.addMeasurement(config(2, 0));
    traces.select(a);
    QCOMPARE(traces.averageSelected(), -1);   // needs two
    traces.select(1, TracesViewModel::Toggle);

    const int average = traces.averageSelected();
    QCOMPARE(average, 2);
    QCOMPARE(name(traces, average), QString("Average 1"));
    QCOMPARE(traces.kind(average), TracesViewModel::Average);
    QCOMPARE(section(traces, average), QString("live"));
    QCOMPARE(slotOf(traces, average), 2);
    QCOMPARE(traces.currentIndex(), average);
    QVERIFY(traces.source(average)->active());

    QCOMPARE(traces.dependentsOf({0}), QStringList{"Average 1"});
    traces.remove({0});
    QCOMPARE(names(traces), QStringList{"Measurement 2"});

    // snapshots only
    const int s1 = traces.storeSnapshot(0);
    traces.select(s1);
    const int s2 = traces.storeSnapshot(0);
    traces.select(s2, TracesViewModel::Toggle);
    QCOMPARE(traces.selectionCount(), 2);
    const int snapshotsAverage = traces.averageSelected();
    QCOMPARE(name(traces, snapshotsAverage), QString("Average 1"));
    QCOMPARE(section(traces, snapshotsAverage), QString("snapshots"));
    QCOMPARE(snapshotsAverage, traces.rowCount() - 1);
}

void TestViewModels::duplicateNames()
{
    auto &traces = *m_app->traces();
    const int a = traces.addMeasurement(config(1, 0));
    QCOMPARE(name(traces, a), QString("Measurement 1"));
    QCOMPARE(name(traces, traces.addMeasurement(config(2, 0))), QString("Measurement 2"));
    traces.rename(0, "Main L");

    const int copy = traces.duplicate(0);
    QCOMPARE(name(traces, copy), QString("Main L (2)"));
    QCOMPARE(traces.kind(copy), TracesViewModel::Live);
    QCOMPARE(slotOf(traces, copy), 2);
    QCOMPARE(traces.measurement(copy)->dataChanel(), 1u);
    QVERIFY(!traces.measurement(copy)->active());   // not measuring
    QCOMPARE(name(traces, traces.duplicate(0)), QString("Main L (3)"));
    QCOMPARE(traces.uniqueName("Measurement 2"), QString("Measurement 3"));
}

void TestViewModels::measuringAndPause()
{
    auto &traces = *m_app->traces();
    const int a = traces.addMeasurement(config(1, 0));
    const int b = traces.addMeasurement(config(2, 0));
    QVERIFY(!traces.measuring());

    QSignalSpy measuring(&traces, &TracesViewModel::measuringChanged);
    traces.startAll();
    QVERIFY(traces.measuring());
    QCOMPARE(measuring.count(), 1);
    QVERIFY(traces.measurement(a)->active() && traces.measurement(b)->active());

    traces.setPaused(b, true);
    QVERIFY(!traces.measurement(b)->active());
    QVERIFY(traces.measuring());

    // A measurement added while measuring starts at once.
    const int c = traces.addMeasurement(config(3, 0));
    QVERIFY(traces.measurement(c)->active());

    traces.stopAll();
    QVERIFY(!traces.measuring());
    QVERIFY(!traces.measurement(a)->active());

    traces.startAll();
    QVERIFY(!traces.measurement(b)->active());   // still paused
    QVERIFY(traces.measurement(a)->active());

    // With no live measurement left, measuring ends.
    traces.remove({0, 1, 2});
    QCOMPARE(traces.rowCount(), 0);
    QVERIFY(!traces.measuring());
}

// The Inspector's measurement block (§5.4, §5.7, D8): the plain-language
// choices map onto OSM's settings and back.
// §3: the interface leaving while it measures stops measuring, and a
// banner names it as it was listed. Reconnect starts again once it is
// back, and says it is not connected until then; Choose interface… opens
// Setup. Leaving while nothing measures says nothing.
void TestViewModels::deviceLostStopsMeasuring()
{
    const auto plugin = m_plugin;
    QVERIFY(plugin);
    auto &traces = *m_app->traces();
    auto &banners = *m_app->banners();
    traces.addMeasurement(config(1, 0));

    plugin->setConnected(false);
    QVERIFY(!banners.contains("device"));
    plugin->setConnected(true);

    traces.startAll();
    QVERIFY(traces.measuring());
    plugin->setConnected(false);
    QVERIFY(!traces.measuring());
    QVERIFY(banners.contains("device"));
    QCOMPARE(banners.id(), QString("device"));
    QCOMPARE(banners.text(), QString("Simulated interface was disconnected. Measuring has stopped."));
    QCOMPARE(banners.kind(), static_cast<int>(BannerViewModel::Error));
    QCOMPARE(banners.actions(), QStringList({"Reconnect", "Choose interface…"}));

    banners.trigger(0);   // still unplugged
    QVERIFY(!traces.measuring());
    QCOMPARE(banners.text(), QString("Simulated interface is not connected. Connect it, or pick another interface."));
    banners.dismiss();

    plugin->setConnected(true);
    traces.startAll();
    QVERIFY(traces.measuring());
    plugin->setConnected(false);
    plugin->setConnected(true);
    QVERIFY(banners.contains("device"));
    banners.trigger(0);   // back: Reconnect
    QVERIFY(traces.measuring());
    QVERIFY(!banners.contains("device"));

    plugin->setConnected(false);
    banners.trigger(1);
    QVERIFY(m_app->setup()->isOpen());
    m_app->setup()->close();
    plugin->setConnected(true);
}

// Driver (DESIGN.md §6.1, D80): shown with inputs from two backends, it
// picks which backend's interfaces the Interface list holds; "ASIO" reads
// "ASIO®". A build without ASIO never shows its logo.
void TestViewModels::setupDrivers()
{
    auto &setup = *m_app->setup();
    // "Simulated", and the computer's own backend if it has an input:
    // macOS runners have one, Linux and Windows runners none
    const auto own = setup.drivers();
    QVERIFY(own.contains("Simulated"));
    setup.setDeviceId(DEVICE);
    QCOMPARE(setup.driverDevices().size(), 1);

    m_app->context().audio().addPlugin(QSharedPointer<NamedPlugin>::create("ASIO", "second"));
    QTRY_COMPARE(setup.drivers().size(), own.size() + 1);
    QVERIFY(setup.drivers().contains("Simulated") && setup.drivers().contains("ASIO"));
    QVERIFY(setup.driverNames().contains(QString("ASIO\u00AE")));
    QVERIFY(!setup.driverNames().contains(QString("ASIO")));
    // D80: an ASIO build that offers ASIO shows the logo; other builds never
#ifdef USE_ASIO
    QVERIFY(setup.asioLogo());
#else
    QVERIFY(!setup.asioLogo());
#endif

    setup.setDeviceId(DEVICE);
    QCOMPARE(setup.driver(), QString("Simulated"));
    QCOMPARE(setup.driverDevices().size(), 1);
    QCOMPARE(setup.driverDevices().value(0).toMap().value("deviceId").toString(), DEVICE);

    QSignalSpy changed(&setup, &SetupViewModel::deviceChanged);
    setup.setDriver("ASIO");
    QCOMPARE(setup.driver(), QString("ASIO"));
    QCOMPARE(setup.deviceId(), QString("second"));
    QVERIFY(changed.count() > 0);
    QCOMPARE(setup.deviceSummary(), QString("5 inputs · 0 outputs"));
    const auto devices = setup.driverDevices();
    QCOMPARE(devices.size(), 1);
    QCOMPARE(devices.value(0).toMap().value("name").toString(), QString("ASIO interface"));

    setup.setDriver("Simulated");
    QCOMPARE(setup.deviceId(), DEVICE);
    // the device decides: picking one sets its backend
    setup.setDeviceId("second");
    QCOMPARE(setup.driver(), QString("ASIO"));
    setup.setDeviceId(DEVICE);
}

void TestViewModels::measurementSettings()
{
    QCOMPARE(MeasurementSettingsViewModel::fftSize(Meta::Measurement::FFT14), 16384u);
    QCOMPARE(MeasurementSettingsViewModel::resolutionText(Meta::Measurement::FFT14, 48000),
             QString("16384-point FFT · 2.9 Hz bins · 341 ms window"));
    QCOMPARE(MeasurementSettingsViewModel::resolutionOf(Meta::Measurement::FFT13), 0);
    QCOMPARE(MeasurementSettingsViewModel::resolutionOf(Meta::Measurement::FFT14), 1);
    QCOMPARE(MeasurementSettingsViewModel::resolutionOf(Meta::Measurement::FFT15), 2);
    QCOMPARE(MeasurementSettingsViewModel::resolutionOf(Meta::Measurement::FFT16),
             static_cast<int>(MeasurementSettingsViewModel::CustomResolution));

    auto &traces = *m_app->traces();
    const int row = traces.addMeasurement(config(1, 0));
    traces.select(row);
    auto *settings = traces.current()->measurement();
    QVERIFY(settings->valid());
    QSignalSpy edited(&traces, &TracesViewModel::edited);

    settings->setResolution(MeasurementSettingsViewModel::Detailed);
    QCOMPARE(traces.measurement(row)->mode(), Meta::Measurement::FFT15);
    settings->setAveraging(MeasurementSettingsViewModel::Short);   // low-pass 1 Hz (D8)
    QCOMPARE(traces.measurement(row)->averageType(), Meta::Measurement::LPF);
    QCOMPARE(traces.measurement(row)->filtersFrequency(), Filter::Frequency::OneHz);
    settings->setAveraging(MeasurementSettingsViewModel::Long);    // low-pass 0.25 Hz
    QCOMPARE(traces.measurement(row)->filtersFrequency(), Filter::Frequency::FourthHz);
    settings->setAveraging(MeasurementSettingsViewModel::AveragingOff);
    QCOMPARE(traces.measurement(row)->averageType(), Meta::Measurement::Off);
    settings->setDelaySamples(96);
    QCOMPARE(traces.measurement(row)->delay(), 96);
    QCOMPARE(settings->delayText(), m_app->appearance()->delayText(2.0));
    // one edit each, none for a value that is already set
    QCOMPARE(edited.count(), 5);
    settings->setDelaySamples(96);
    settings->setResolution(MeasurementSettingsViewModel::Detailed);
    QCOMPARE(edited.count(), 5);

    // the reference list: the inputs, then the two choices without one
    const auto options = settings->referenceOptions();
    QCOMPARE(options.size(), m_app->inputs()->inputChannels(DEVICE).size() + 2);
    QCOMPARE(options.at(options.size() - 2), QString("No loopback cable (internal reference)"));
    QCOMPARE(options.last(), QString("None (RTA only)"));
    settings->setReferenceIndex(static_cast<int>(options.size()) - 1);
    QVERIFY(traces.isRtaOnly(row));
    settings->setReferenceIndex(0);
    QVERIFY(!traces.isRtaOnly(row));
    QCOMPARE(traces.measurement(row)->referenceChanel(), 0u);
}

// §15: a session file keeps the traces, their interface state and the
// layout; opening one leaves the measurements stopped (§3).
// §5.4: the Averaging tooltip's settle times. A +6 dB step (1 to 2) into
// the engine's own low-pass filter, once per transform (80 ms) as
// Measurement runs it, until the output stays within 1 % of the step (D45's
// measure), plus the time the Balanced window (16384 samples at 48 kHz)
// takes to fill with the new signal. The step is measured against the
// filter's own steady output, so U16's +0.17 % gain at 1/4 Hz plays no part.
//
// The stated values are whole seconds, compared exactly. Each time must also
// be at least one transform from a rounding boundary: a compiler that rounds
// the float recursion differently (FMA on arm64) may move the 1 % crossing
// by one transform, and that must not change the stated second.
void TestViewModels::averagingSettleTimes()
{
    using Settings = MeasurementSettingsViewModel;
    const std::pair<int, Filter::Frequency> choices[] = {
        {Settings::Short, Filter::Frequency::OneHz},
        {Settings::Medium, Filter::Frequency::HalfHz},
        {Settings::Long, Filter::Frequency::FourthHz},
    };
    const double step = Measurement::TIMER_INTERVAL / 1000.0;
    const double window = 16384.0 / 48000.0;
    for (const auto &[choice, frequency] : choices) {
        Filter::BesselLPF<float> filter;
        filter.setFrequency(frequency);
        float before = 0;
        for (int i = 0; i < 10000; ++i) {
            before = filter(1.f);
        }
        std::vector<float> after(2000);
        for (auto &value : after) {
            value = filter(2.f);
        }
        const double change = after.back() - before;
        int settled = 0;
        for (int i = 0; i < static_cast<int>(after.size()); ++i) {
            if (std::abs(after[static_cast<size_t>(i)] - after.back()) > 0.01 * change) {
                settled = i + 1;
            }
        }
        const double seconds = settled * step + window;
        qInfo("averaging %d: settled to 1 %% after %d transforms, %.2f s with the window", choice, settled, seconds);
        QCOMPARE(qRound(seconds), Settings::SETTLE_SECONDS[choice]);
        const double boundary = std::abs(seconds - std::floor(seconds) - 0.5);
        QVERIFY2(boundary >= step, qPrintable(QString("%1 s is within a transform of a rounding boundary").arg(seconds)));
    }
}

// OSM's Octave up and Octave down (PARITY.md §4): exact doubling and
// halving, refused where they would leave the popover's 1 Hz to 24 kHz.
// Steps follow at once, however quickly they come: the engine applies a
// frequency on its own thread later, so the view model steps from what it
// last asked for, never from the engine's value (two quick clicks once
// both read 2000 Hz and landed on 1000).
void TestViewModels::sineOctaveSteps()
{
    auto &generator = *m_app->generator();
    QSignalSpy changed(&generator, &GeneratorViewModel::settingsChanged);

    generator.setFrequency(1000);
    changed.clear();
    QVERIFY(generator.octaveUp());
    QCOMPARE(generator.frequency(), 2000);
    QCOMPARE(changed.count(), 1);
    QVERIFY(generator.octaveDown());
    QVERIFY(generator.octaveDown());
    QCOMPARE(generator.frequency(), 500);

    generator.setFrequency(GeneratorViewModel::MaxFrequency);
    changed.clear();
    QVERIFY(!generator.octaveUp());
    QCOMPARE(changed.count(), 0);
    generator.setFrequency(12001);   // 24 002 Hz is past the end
    QVERIFY(!generator.octaveUp());
    QVERIFY(generator.octaveDown());   // whole hertz, rounded: 6000.5 to 6001
    QCOMPARE(generator.frequency(), 6001);

    generator.setFrequency(2);
    QVERIFY(generator.octaveDown());
    QCOMPARE(generator.frequency(), static_cast<int>(GeneratorViewModel::MinFrequency));
    QVERIFY(!generator.octaveDown());   // 0.5 Hz is below the start
    QCOMPARE(generator.frequency(), 1);

    // the sweep's ends are kept the same way
    generator.setStartFrequency(40);
    generator.setEndFrequency(16000);
    QCOMPARE(generator.startFrequency(), 40);
    QCOMPARE(generator.endFrequency(), 16000);
}

// D63 (PLAN.md open question 19), the rule: the generator reports the end
// of Play's fade-in once, when the fade reaches the level or a lower level
// cuts it short; not after a level change while playing (no fade), nor
// after Stop during the fade. The app then resets the measuring transfer
// functions: a reference input or the internal one, not RTA only, not
// paused, not stopped.
void TestViewModels::playResetsWhichAverages()
{
    auto &generator = *m_app->generator();
    generator.setDeviceId(DEVICE);
    generator.setOutputChannels({0});
    QSignalSpy finished(&generator, &GeneratorViewModel::fadeInFinished);

    generator.setLevel(-50);   // a 0.5 s fade
    generator.play();
    QVERIFY(generator.fading());
    QVERIFY(finished.wait(2000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(!generator.fading());
    QCOMPARE(generator.gain(), -50.0);

    generator.setLevel(-45);   // up, while playing: at once
    generator.setLevel(-55);   // down: at once
    QCOMPARE(generator.gain(), -55.0);
    QCOMPARE(finished.count(), 1);

    generator.stop();
    generator.setLevel(-20);
    generator.play();
    QTest::qWait(200);
    generator.stop();          // during the fade
    QTest::qWait(300);
    QCOMPARE(finished.count(), 1);

    generator.play();
    QVERIFY(generator.fading());
    generator.setLevel(GeneratorViewModel::MIN_LEVEL);   // below the fade's gain: ends it
    QVERIFY(!generator.fading());
    QCOMPARE(finished.count(), 2);
    generator.stop();

    auto &traces = *m_app->traces();
    traces.addMeasurement(config(1, 0));
    traces.addMeasurement(config(2, MeasurementConfig::INTERNAL_REFERENCE));
    traces.addMeasurement(config(3, MeasurementConfig::NO_REFERENCE));
    const int paused = traces.addMeasurement(config(4, 0));
    traces.stopAll();
    QCOMPARE(traces.resetTransferFunctionAverages(), 0);   // not measuring
    traces.startAll();
    traces.setPaused(paused, true);
    QCOMPARE(traces.resetTransferFunctionAverages(), 2);
    traces.stopAll();
}

void TestViewModels::sessionRoundTrip()
{
    auto &traces = *m_app->traces();
    auto &session = *m_app->session();
    QSignalSpy modified(&session, &SessionViewModel::modifiedChanged);

    const int a = traces.addMeasurement(config(1, 0));
    traces.rename(a, "Main L");
    const int b = traces.addMeasurement(config(2, MeasurementConfig::NO_REFERENCE));
    traces.rename(b, "Room");
    traces.measurement(b)->setDelay(123);
    const int s = traces.storeSnapshot(a);
    traces.rename(s, "Before EQ");
    traces.setVisible(s, false);
    traces.setPaused(b, true);
    traces.setCustomColor(b, QColor(200, 100, 50));
    m_app->layout()->setLayout(LayoutViewModel::Impulse);
    traces.startAll();
    QVERIFY(session.modified());
    QVERIFY(modified.count() >= 1);
    const auto before = traces.toJson();

    const QString path = QDir(m_dir->path()).filePath("venue");
    QVERIFY(session.saveAs(QUrl::fromLocalFile(path)));
    QVERIFY(!session.modified());
    QCOMPARE(session.title(), QString("venue"));
    QVERIFY(QFile::exists(path + ".rigtune"));
    QCOMPARE(session.recentFiles().value(0), path + ".rigtune");

    session.newSession();
    QCOMPARE(traces.rowCount(), 0);
    QCOMPARE(session.title(), QString("Untitled"));
    QVERIFY(!session.modified());
    m_app->layout()->setLayout(LayoutViewModel::TransferFunction);

    QVERIFY(session.open(QUrl::fromLocalFile(path + ".rigtune")));
    QCOMPARE(names(traces), (QStringList{"Main L", "Room", "Before EQ"}));
    QCOMPARE(traces.kind(0), TracesViewModel::Live);
    QCOMPARE(traces.kind(2), TracesViewModel::Snapshot);
    QCOMPARE(section(traces, 2), QString("snapshots"));
    QVERIFY(!role(traces, 2, TracesViewModel::VisibleRole).toBool());
    QVERIFY(traces.isRtaOnly(1));
    QVERIFY(role(traces, 1, TracesViewModel::PausedRole).toBool());
    QCOMPARE(slotOf(traces, 0), 0);
    QCOMPARE(slotOf(traces, 1), -1);
    QCOMPARE(traces.source(1)->color(), QColor(200, 100, 50));
    QCOMPARE(slotOf(traces, 2), 0);
    QCOMPARE(traces.measurement(1)->delay(), 123);
    QCOMPARE(traces.measurement(0)->dataChanel(), 1u);
    QCOMPARE(traces.measurement(0)->referenceChanel(), 0u);
    QCOMPARE(m_app->layout()->layout(), static_cast<int>(LayoutViewModel::Impulse));
    QVERIFY(!traces.measuring());
    QVERIFY(!traces.measurement(0)->active());
    QVERIFY(!session.modified());
    QCOMPARE(session.title(), QString("venue"));
    QCOMPARE(traces.measuredWith(2), before.value("traces").toArray().at(2).toObject().value("measuredWith").toString());
    QVERIFY(!traces.measuredWith(2).isEmpty());

    QVERIFY(session.save());
    traces.rename(0, "Main R");
    QVERIFY(session.modified());
}

// §3: a clean quit keeps the session for the next start.
void TestViewModels::restoreLastSession()
{
    m_app->settings().setSetupDone(true);
    m_app->startUp();
    const int a = m_app->traces()->addMeasurement(config(1, 0));
    m_app->traces()->rename(a, "Main L");
    m_app->traces()->startAll();
    m_app.reset();   // quits

    const QDir data(QDir(m_dir->path()).filePath("data"));
    QVERIFY(data.exists("last.rigtune"));
    QVERIFY(!data.exists("running"));
    QVERIFY(!data.exists("autosave.rigtune"));

    m_app = makeApp(m_dir->path());
    m_app->startUp();
    QCOMPARE(names(*m_app->traces()), QStringList{"Main L"});
    QVERIFY(!m_app->traces()->measuring());
    QVERIFY(!m_app->session()->modified());
    QCOMPARE(m_app->session()->title(), QString("Untitled"));
    QVERIFY(m_app->banners()->contains("start"));
    QVERIFY(data.exists("running"));

    // without "Restore the last session" (§16.3)
    m_app->settings().setRestoreLastSession(false);
    m_app.reset();
    m_app = makeApp(m_dir->path());
    m_app->startUp();
    QCOMPARE(m_app->traces()->rowCount(), 0);
}

// §3: after a crash the autosave is offered; quitting before answering
// keeps it; Restore brings it back unsaved, Start fresh drops it.
void TestViewModels::recoveryAfterACrash()
{
    m_app->settings().setSetupDone(true);
    m_app->startUp();
    const int a = m_app->traces()->addMeasurement(config(1, 0));
    m_app->traces()->rename(a, "Main L");
    QVERIFY(m_app->session()->autosaveNow());

    // A crash leaves the marker and the autosave: keep copies, since a
    // clean quit removes them.
    const QDir data(QDir(m_dir->path()).filePath("data"));
    QVERIFY(data.exists("running"));
    QVERIFY(QFile::copy(data.filePath("running"), data.filePath("running.crash")));
    QVERIFY(QFile::copy(data.filePath("autosave.rigtune"), data.filePath("autosave.crash")));
    m_app.reset();
    QVERIFY(QFile::remove(data.filePath("last.rigtune")));
    QVERIFY(QFile::rename(data.filePath("running.crash"), data.filePath("running")));
    QVERIFY(QFile::rename(data.filePath("autosave.crash"), data.filePath("autosave.rigtune")));

    m_app = makeApp(m_dir->path());
    m_app->startUp();
    QVERIFY(m_app->session()->recoveryAvailable());
    QVERIFY(!m_app->session()->recoveryTime().isEmpty());
    QCOMPARE(m_app->traces()->rowCount(), 0);

    // quit with the question open
    m_app.reset();
    QVERIFY(data.exists("running"));
    QVERIFY(data.exists("autosave.rigtune"));

    m_app = makeApp(m_dir->path());
    m_app->startUp();
    QVERIFY(m_app->session()->recoveryAvailable());
    m_app->session()->restoreRecovery();
    QVERIFY(!m_app->session()->recoveryAvailable());
    QCOMPARE(names(*m_app->traces()), QStringList{"Main L"});
    QVERIFY(m_app->session()->modified());
    QVERIFY(m_app->banners()->contains("restored"));
    QVERIFY(!m_app->traces()->measuring());

    // again, and this time start fresh
    QVERIFY(m_app->session()->autosaveNow());
    QVERIFY(QFile::copy(data.filePath("running"), data.filePath("running.crash")));
    QVERIFY(QFile::copy(data.filePath("autosave.rigtune"), data.filePath("autosave.crash")));
    m_app.reset();
    QFile::remove(data.filePath("last.rigtune"));
    QVERIFY(QFile::rename(data.filePath("running.crash"), data.filePath("running")));
    QVERIFY(QFile::rename(data.filePath("autosave.crash"), data.filePath("autosave.rigtune")));
    m_app = makeApp(m_dir->path());
    m_app->startUp();
    QVERIFY(m_app->session()->recoveryAvailable());
    m_app->session()->discardRecovery();
    QVERIFY(!m_app->session()->recoveryAvailable());
    QCOMPARE(m_app->traces()->rowCount(), 0);
    QVERIFY(!data.exists("autosave.rigtune"));
    QVERIFY(data.exists("running"));
}

// §4, §11, §12: one table for the menus, the palette and the sheet.
// PARITY.md §6: the window's size, position, and maximized or full-screen
// state come back at the next start (app/main.cpp saves them on quit).
void TestViewModels::windowStateRoundTrip()
{
    const QString path = QDir(m_dir->path()).filePath(QStringLiteral("window.ini"));
    {
        Settings settings(path);
        QVERIFY(!settings.windowGeometry().isValid());
        QVERIFY(!settings.windowMaximized());
        QVERIFY(!settings.windowFullScreen());
        settings.setWindowGeometry(QRect(40, 50, 1200, 800), false, true);
    }
    Settings settings(path);
    QCOMPARE(settings.windowGeometry(), QRect(40, 50, 1200, 800));
    QVERIFY(!settings.windowMaximized());
    QVERIFY(settings.windowFullScreen());
    settings.setWindowGeometry(QRect(40, 50, 1200, 800), true);
    QVERIFY(settings.windowMaximized());
    QVERIFY(!settings.windowFullScreen());
}

void TestViewModels::commands()
{
    auto &commands = *m_app->commands();
    auto &traces = *m_app->traces();

    QVERIFY(!commands.isEnabled("measure.store"));
    QVERIFY(!commands.isEnabled("measure.findDelay"));
    QVERIFY(!commands.isEnabled("edit.duplicate"));
    // the wavelength calculator: in the palette by name and by what it uses
    QVERIFY(commands.isEnabled("help.wavelength"));
    QVERIFY(containsCommand(commands.search("wavelength"), "help.wavelength"));
    QVERIFY(containsCommand(commands.search("speed of sound"), "help.wavelength"));
    // one that waits for a snapshot (§15)
    QVERIFY(commands.isEnabled("file.import"));
    QVERIFY(!commands.isEnabled("file.exportSnapshot"));
    QCOMPARE(commands.reason("file.exportSnapshot"), QString("Select a snapshot first."));

    traces.addMeasurement(config(1, 0));
    QVERIFY(commands.isEnabled("measure.store"));
    QVERIFY(commands.isEnabled("edit.duplicate"));
    QVERIFY(commands.trigger("edit.duplicate"));
    QCOMPARE(traces.liveCount(), 2);
    QVERIFY(commands.trigger("measure.startStop"));
    QVERIFY(traces.measuring());
    QVERIFY(commands.trigger("measure.startStop"));
    QVERIFY(!traces.measuring());

    QVERIFY(commands.trigger("view.layout.2"));
    QCOMPARE(m_app->layout()->layout(), static_cast<int>(LayoutViewModel::Impulse));

    QSignalSpy ui(m_app.get(), &AppViewModel::uiAction);
    QVERIFY(commands.trigger("help.wavelength"));
    QVERIFY(commands.trigger("app.palette"));
    QCOMPARE(ui.count(), 2);
    QCOMPARE(ui.at(0).first().toString(), QString("help.wavelength"));
    QCOMPARE(ui.at(1).first().toString(), QString("app.palette"));

    // the palette: initials, and the recent command first
    QVERIFY(containsCommand(commands.search("ss"), "measure.store"));
    QVERIFY(containsCommand(commands.search("go to measurement 2"), "trace." + traces.source(1)->uuid().toString(QUuid::WithoutBraces)));
    QCOMPARE(commands.recent().value(0), QString("app.palette"));
    const auto empty = commands.search({});
    QVERIFY(!empty.isEmpty());
    QCOMPARE(empty.first().toMap().value("commandId").toString(), QString("app.palette"));
    QVERIFY(empty.first().toMap().value("recent").toBool());

    // the sheet: every row has keys, in group order
    const auto sheet = commands.sheet();
    QVERIFY(sheet.size() > 20);
    QStringList groups;
    for (const auto &row : sheet) {
        const auto map = row.toMap();
        QVERIFY2(!map.value("keys").toString().isEmpty(), qPrintable(map.value("action").toString()));
        const auto group = map.value("group").toString();
        if (groups.isEmpty() || groups.last() != group) {
            QVERIFY2(!groups.contains(group), qPrintable(group));
            groups << group;
        }
    }
    QCOMPARE(groups, commands.groups());

    // Space and S are single keys: off while a text field has focus.
    const int start = [&commands]() {
        for (int row = 0; row < commands.rowCount(); ++row) {
            if (commands.data(commands.index(row), CommandRegistry::IdRole).toString() == "measure.startStop") {
                return row;
            }
        }
        return -1;
    }();
    QVERIFY(start >= 0);
    QVERIFY(commands.data(commands.index(start), CommandRegistry::SingleKeyRole).toBool());

    // no two commands share a key (PARITY.md §8): a shortcut would then
    // reach only one of them
    QHash<QString, QString> owners;
    for (int row = 0; row < commands.rowCount(); ++row) {
        const QModelIndex index = commands.index(row);
        const QString id = commands.data(index, CommandRegistry::IdRole).toString();
        for (const auto &text : commands.data(index, CommandRegistry::SequencesRole).toStringList()) {
            const QString key = QKeySequence(text).toString(QKeySequence::PortableText);
            QVERIFY2(!owners.contains(key), qPrintable(key + ": " + owners.value(key) + " and " + id));
            owners.insert(key, id);
        }
    }
    QVERIFY(owners.size() > 30);
}

// §12, D72: the whole sheet as an A4 PDF, whatever the search; a file
// that can't be written gives the banner. Its text is compressed in the
// file, so the test checks the document's structure, not the words.
void TestViewModels::shortcutSheetExportsAsPdf()
{
    auto &commands = *m_app->commands();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("shortcuts.pdf");
    QSignalSpy messages(&commands, &CommandRegistry::message);
    QVERIFY(commands.exportSheet(QUrl::fromLocalFile(path)));
    QCOMPARE(messages.count(), 0);
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto pdf = file.readAll();
    QVERIFY(pdf.startsWith("%PDF-"));
    // A4, 210 × 297 mm: 595.3 × 841.9 points, written to whole or
    // fractional points depending on the writer's rounding
    const auto box = QRegularExpression(QStringLiteral("/MediaBox \\[0 0 ([0-9.]+) ([0-9.]+)\\]")).match(QString::fromLatin1(pdf));
    QVERIFY(box.hasMatch());
    QVERIFY2(std::abs(box.captured(1).toDouble() - 595.3) < 1 && std::abs(box.captured(2).toDouble() - 841.9) < 1,
             qPrintable(box.captured(0)));
    // one or two pages: about 60 rows at 10 pt
    const auto pages = QRegularExpression(QStringLiteral("/Type\\s*/Page[^s]")).globalMatch(QString::fromLatin1(pdf));
    int count = 0;
    for (auto it = pages; it.hasNext(); it.next()) {
        ++count;
    }
    QVERIFY2(count >= 1 && count <= 2, qPrintable(QString::number(count)));

    // nowhere to write: false, and a message for the banner
    QVERIFY(!commands.exportSheet(QUrl::fromLocalFile(dir.filePath("missing/shortcuts.pdf"))));
    QCOMPARE(messages.count(), 1);
    QVERIFY(messages.first().first().toString().contains("shortcuts.pdf"));
    QCOMPARE(m_app->banners()->id(), QString("export"));
}

// §5.8, D47: the meters show the inputs the live measurements use, the
// format is the device's, the signal text follows the generator.
//
// The reference meter with the signal on: the level is a peak ceiling
// (D43), so at level -20 the peak is at most -20 dBFS, and at least the
// slow level, -35.8. Bounds -60 and -3 (the meter's range and the "hot"
// line) only check that it shows the signal; tst_inputmonitor checks the
// levels themselves. With the signal off, the loopback carries exact
// zeros, and once the peak's one-second window has passed the meter reads
// minus infinity.
void TestViewModels::statusBar()
{
    auto &status = *m_app->status();
    auto &meters = *status.meters();
    QCOMPARE(meters.rowCount(), 0);
    QCOMPARE(status.signalText(), QString("Test signal off"));

    m_app->traces()->addMeasurement(config(1, 0));
    QTRY_COMPARE_WITH_TIMEOUT(meters.rowCount(), 2, 2000);
    QCOMPARE(meters.channelAt(0), 0);
    QCOMPARE(meters.channelAt(1), 1);
    QCOMPARE(meters.data(meters.index(1), MeterListModel::LabelRole).toString(), QString("In 2"));
    QVERIFY(m_app->context().inputMonitor().isOpen());
    QCOMPARE(status.formatText(), QString("48 kHz · %1 samples").arg(SimulatedPlugin::BLOCK));

    m_app->generator()->setDeviceId(DEVICE);
    m_app->generator()->setOutputChannels({0});
    m_app->generator()->setLevel(-20);
    m_app->generator()->play();
    QCOMPARE(status.signalText(), QString("● Pink noise ") + MINUS + "20 dBFS");
    QCOMPARE(status.signalAccessibleText(), QString("Test signal playing, Pink noise, ") + MINUS + "20 dBFS");
    QTest::qWait(3000);   // the fade, 2 s, then a part of the peak window
    const double peak = meters.data(meters.index(0), MeterListModel::PeakRole).toDouble();
    QVERIFY2(peak > -60 && peak < -3, qPrintable(QString::number(peak)));
    QVERIFY(!meters.anyClipped());
    QCOMPARE(meters.clippedText(), QString());
    QCOMPARE(meters.data(meters.index(0), MeterListModel::AccessibleRole).toString(),
             QString("Input 1, %1 dBFS").arg(meters.data(meters.index(0), MeterListModel::LevelTextRole).toString()));

    m_app->generator()->stop();
    QCOMPARE(status.signalText(), QString("Test signal off"));
    QCOMPARE(status.signalAccessibleText(), QString("Test signal off"));
    QTRY_COMPARE_WITH_TIMEOUT(meters.data(meters.index(0), MeterListModel::LevelTextRole).toString(),
                              MINUS + QString("\u221e"), 2500);
}

// §17.1: the focus ring shows from a key press until the next pointer
// press, wherever the events go; §17.5: reduced motion is the OS's.
void TestViewModels::focusRingFollowsTheInput()
{
    auto &appearance = *m_app->appearance();
    QObject target;
    QSignalSpy changed(&appearance, &AppearanceViewModel::keyboardFocusVisibleChanged);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(1, 1), QPointF(1, 1), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &press);
    QVERIFY(!appearance.keyboardFocusVisible());
    changed.clear();

    QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &tab);
    QVERIFY(appearance.keyboardFocusVisible());
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_Tab, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &release);
    QVERIFY(appearance.keyboardFocusVisible());
    QCOMPARE(changed.count(), 1);

    QCoreApplication::sendEvent(&target, &press);
    QVERIFY(!appearance.keyboardFocusVisible());
    QCOMPARE(changed.count(), 2);

    const auto *hints = QGuiApplication::styleHints()->accessibility();
    QCOMPARE(appearance.reducedMotion(), hints->motionPreference() == Qt::MotionPreference::ReducedMotion);
}

// §17.2: the plots' summary for a screen reader, and frequencies in words.
void TestViewModels::plotSummaryReadsThePlots()
{
    QCOMPARE(Format::spokenFrequency(20), QString("20 hertz"));
    QCOMPARE(Format::spokenFrequency(2.9), QString("2.9 hertz"));
    QCOMPARE(Format::spokenFrequency(31.5), QString("31.5 hertz"));
    QCOMPARE(Format::spokenFrequency(1250), QString("1.25 kilohertz"));
    QCOMPARE(Format::spokenFrequency(20000), QString("20 kilohertz"));
    QCOMPARE(Format::spokenFrequency(12345), QString("12.3 kilohertz"));

    const auto &layout = *m_app->layout();
    const auto plot = [](int type) {
        return QVariant(QVariantMap {{"type", type}, {"share", 0.5}});
    };
    const double none = std::numeric_limits<double>::quiet_NaN();
    QCOMPARE(layout.plotSummary({plot(LayoutViewModel::Magnitude)}, 3, 20, 20000, 1250, false),
             QString("Magnitude plot, 3 traces, 20 hertz to 20 kilohertz, crosshair at 1.25 kilohertz"));
    QCOMPARE(layout.plotSummary({plot(LayoutViewModel::Magnitude), plot(LayoutViewModel::CompareDifference),
                                 plot(LayoutViewModel::Phase), plot(LayoutViewModel::CompareDifferencePhase)},
                                1, 20, 20000, 1000, true),
             QString("Magnitude, difference, phase and phase difference plots, 1 trace, 20 hertz to 20 kilohertz, "
                     "crosshair pinned at 1 kilohertz"));
    QCOMPARE(layout.plotSummary({plot(LayoutViewModel::Rta), plot(LayoutViewModel::SplPanel)}, 0, 31.5, 16000, none, false),
             QString("RTA and SPL plots, 0 traces, 31.5 hertz to 16 kilohertz"));
    // time plots have no frequency range
    QCOMPARE(layout.plotSummary({plot(LayoutViewModel::ImpulseResponse)}, 2, 20, 20000, 1000, false),
             QString("Impulse plot, 2 traces"));
}

// §17.2: a clipped input says so in its meter's text, and the clipped
// inputs together make the text a screen reader announces.
void TestViewModels::metersReadClipping()
{
    MeterListModel meters;
    MeterListModel::Meter a, b, c;
    a.channel = 0;
    a.peak = -23;
    b.channel = 1;
    b.peak = 0;
    b.clipped = true;
    c.channel = 3;
    c.peak = 0;
    meters.setMeters({a, b, c});
    QVERIFY(meters.anyClipped());
    QCOMPARE(meters.clippedText(), QString("Clipping: In 2"));
    QCOMPARE(meters.data(meters.index(1), MeterListModel::AccessibleRole).toString(),
             QString("Input 2, 0 dBFS, clipping"));
    QCOMPARE(meters.data(meters.index(0), MeterListModel::AccessibleRole).toString(),
             QString("Input 1, ") + MINUS + "23 dBFS");
    c.clipped = true;
    meters.setMeters({a, b, c});
    QCOMPARE(meters.clippedText(), QString("Clipping: In 2, In 4"));
    b.clipped = c.clipped = false;
    meters.setMeters({a, b, c});
    QVERIFY(!meters.anyClipped());
    QCOMPARE(meters.clippedText(), QString());
}

// D45 on the loopback: Mic 1 hears the reference 48 samples (1 ms) late.
//
// Tolerance: one sample. The delay finder's estimate is an integer sample
// position, the peak of the impulse response; Mic 1's +6 dB bump at 1 kHz
// leaves the peak at the direct sound. PLAN.md's acceptance criterion for
// Setup is the same one sample.
//
// Quality Good: at level -10 the mic hears the signal at about -26 dBFS
// against its noise at -60 dBFS, 34 dB of SNR; coherence then sits near
// 1 / (1 + 10^-3.4) = 0.9996, far above Good's 0.9.
// The wavelength calculator (DESIGN.md §11) at 343 m/s, the crosshair
// readout's speed. The conversions are a division each, so they agree with
// the hand-worked values below to within rounding of the last bits: 1e-12
// relative is far below the 4 digits shown. Lengths in feet use the exact
// 0.3048 m foot.
void TestViewModels::wavelengthCalculator()
{
    constexpr double RELATIVE = 1e-12;
    auto near = [](double actual, double expected) {
        return std::abs(actual - expected) <= RELATIVE * std::abs(expected);
    };
    WavelengthViewModel calculator;
    QSignalSpy changed(&calculator, &WavelengthViewModel::changed);
    QCOMPARE(calculator.frequency(), 1000.0);
    QVERIFY(near(calculator.period(), 1.0));
    QVERIFY(near(calculator.wavelength(), 0.343));
    QVERIFY(near(calculator.halfWavelength(), 0.1715));
    QCOMPARE(calculator.lengthUnit(), QString("m"));

    calculator.setFrequency(100);
    QCOMPARE(changed.count(), 1);
    QVERIFY(near(calculator.period(), 10.0));
    QVERIFY(near(calculator.wavelength(), 3.43));

    calculator.setPeriod(4);   // 250 Hz
    QVERIFY(near(calculator.frequency(), 250.0));
    QVERIFY(near(calculator.wavelength(), 1.372));
    calculator.setWavelength(6.86);   // 50 Hz
    QVERIFY(near(calculator.frequency(), 50.0));
    calculator.setHalfWavelength(0.343);   // 500 Hz
    QVERIFY(near(calculator.frequency(), 500.0));
    QVERIFY(near(calculator.period(), 2.0));

    // feet: the same frequency, its lengths in feet; typed feet convert back
    calculator.setFeet(true);
    QCOMPARE(calculator.lengthUnit(), QString("ft"));
    QVERIFY(near(calculator.frequency(), 500.0));
    QVERIFY(near(calculator.wavelength(), 0.686 / 0.3048));
    calculator.setWavelength(10);   // 3.048 m
    QVERIFY(near(calculator.frequency(), 343 / 3.048));
    QVERIFY(near(calculator.halfWavelength(), 5.0));

    // nonsense changes nothing
    const double before = calculator.frequency();
    changed.clear();
    for (double bad : {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(),
                       std::numeric_limits<double>::infinity()}) {
        calculator.setFrequency(bad);
        calculator.setPeriod(bad);
        calculator.setWavelength(bad);
        calculator.setHalfWavelength(bad);
    }
    QCOMPARE(calculator.frequency(), before);
    QCOMPARE(changed.count(), 0);

    // what the fields show, and what they accept
    QCOMPARE(WavelengthViewModel::number(1000), QString("1000"));
    QCOMPARE(WavelengthViewModel::number(0.343), QString("0.343"));
    QCOMPARE(WavelengthViewModel::number(0.1715), QString("0.1715"));
    QCOMPARE(WavelengthViewModel::number(11.2532808), QString("11.25"));
    QCOMPARE(WavelengthViewModel::number(20000), QString("20000"));
    QCOMPARE(WavelengthViewModel::number(0.0171500), QString("0.01715"));
    QCOMPARE(WavelengthViewModel::parse("2,5"), 2.5);
    QCOMPARE(WavelengthViewModel::parse(" 343 "), 343.0);
    QVERIFY(std::isnan(WavelengthViewModel::parse("12 Hz")));
    QVERIFY(std::isnan(WavelengthViewModel::parse("")));
}

void TestViewModels::findDelayOnTheLoopback()
{
    auto &traces = *m_app->traces();
    const int row = traces.addMeasurement(config(1, 0));
    m_app->generator()->setDeviceId(DEVICE);
    m_app->generator()->setOutputChannels({0});
    m_app->generator()->setLevel(-10);
    m_app->generator()->play();
    traces.startAll();
    // the fade (2.5 s from -60 to -10), then the delay finder's 2 s window
    QTest::qWait(4500);

    QSignalSpy found(&traces, &TracesViewModel::delayFound);
    QSignalSpy notFound(&traces, &TracesViewModel::delayNotFound);
    QCOMPARE(traces.findDelay(row), QString());
    QVERIFY(found.wait(TracesViewModel::FIND_DELAY_CHECK + 2000));
    QCOMPARE(notFound.count(), 0);
    QCOMPARE(found.first().first().toUuid(), traces.source(row)->uuid());
    const int delay = traces.measurement(row)->delay();
    qInfo() << "delay" << delay << "samples, coherence" << traces.meanCoherence(row);
    QVERIFY2(std::abs(delay - 48) <= 1, qPrintable(QString::number(delay)));

    traces.updateQuality();
    QCOMPARE(role(traces, row, TracesViewModel::QualityRole).toInt(), static_cast<int>(TracesViewModel::Good));
    QVERIFY(role(traces, row, TracesViewModel::QualityPercentRole).toInt() >= 90);

    // §14: a step, and undo puts the old delay back.
    auto &undo = *m_app->undo();
    QCOMPARE(undo.undoText(), QString("Undo Find delay"));
    undo.undo();
    QCOMPARE(traces.measurement(row)->delay(), 0);
    undo.redo();
    QCOMPARE(traces.measurement(row)->delay(), delay);

    // An RTA-only measurement has no reference to find a delay against.
    traces.setRtaOnly(row, true);
    QCOMPARE(traces.findDelay(row),
             QString("Find delay needs a reference input. This measurement has none (RTA only)."));
}

// D45: without the test signal there is no peak; the old delay stays.
void TestViewModels::findDelayWithoutSignal()
{
    auto &traces = *m_app->traces();
    const int row = traces.addMeasurement(config(1, 0));
    traces.measurement(row)->setDelay(7);
    traces.startAll();
    QTest::qWait(2500);

    QSignalSpy found(&traces, &TracesViewModel::delayFound);
    QSignalSpy notFound(&traces, &TracesViewModel::delayNotFound);
    QCOMPARE(traces.findDelay(row), QString());
    QVERIFY(notFound.wait(TracesViewModel::FIND_DELAY_CHECK + 2000));
    QCOMPARE(found.count(), 0);
    QCOMPARE(notFound.first().at(1).toString(),
             QString("Couldn't find a clear delay. Make sure the test signal is playing and the mic hears it."));
    QCOMPARE(traces.measurement(row)->delay(), 7);
    // ... and its undo step goes with it (§14).
    QVERIFY(!m_app->undo()->canUndo());
    QVERIFY(!m_app->undo()->canRedo());

    traces.stopAll();
    QCOMPARE(traces.findDelay(row),
             QString("Couldn't find a clear delay. Make sure the test signal is playing and the mic hears it."));
}

// §8: A is the live trace, or of two snapshots the newer; with another
// number selected the bar asks for them; the pickers swap rather than
// choose one trace twice.
// PARITY.md §4: the eight signals OSM offers, without Music-Noise (PLAN
// open question 5), each reaching the engine as its own type; and the
// sweep's duration and the even channels' polarity read back at once, as
// asked, however soon after the change (the engine takes them on its own
// thread), and reach the engine.
void TestViewModels::generatorSettingsReachTheEngine()
{
    auto &generator = *m_app->generator();
    auto &engine = m_app->context().generator();
    const QStringList names{"Pink noise", "White noise", "Sine", "Sine sweep",
                            "Brown noise", "Burst", "MLS", "Sine burst"};
    QCOMPARE(generator.typeNames(), names);
    const int engineTypes[] = {0, 1, 2, 3, 7, 5, 6, 8};   // GeneratorThread's numbers; 4 is Music-Noise
    for (int type = names.size() - 1; type >= 0; --type) {
        generator.setType(type);
        QCOMPARE(generator.typeName(), names[type]);
        QTRY_COMPARE(engine.getType(), engineTypes[type]);
    }

    generator.setDuration(2.5);
    QCOMPARE(generator.duration(), 2.5);
    generator.setDuration(4);
    QCOMPARE(generator.duration(), 4.0);
    QTRY_COMPARE(engine.duration(), 4.0f);

    const bool even = !generator.evenPolarity();
    generator.setEvenPolarity(even);
    QCOMPARE(generator.evenPolarity(), even);
    QTRY_COMPARE(engine.evenPolarity(), even);
}

void TestViewModels::compareChoosesAAndB()
{
    auto &traces = *m_app->traces();
    auto &compare = *m_app->compare();
    auto &commands = *m_app->commands();
    const int live = traces.addMeasurement(config(1, 0));
    const QUuid m = traces.uuidAt(live);
    const QUuid s1 = traces.uuidAt(traces.storeSnapshot(live));
    const QUuid s2 = traces.uuidAt(traces.storeSnapshot(live));
    const int rta = traces.addMeasurement(config(2, MeasurementConfig::NO_REFERENCE));
    QCOMPARE(compare.candidates().size(), 3);   // not the RTA-only one
    QVERIFY(compare.candidates().first().endsWith(QString::fromUtf8(" \u2014 live")));
    QVERIFY(!compare.candidates().contains(name(traces, rta)));

    // a live trace and a snapshot, selected snapshot first
    traces.select(traces.rowOf(s1));
    traces.select(traces.rowOf(m), TracesViewModel::Toggle);
    QVERIFY(commands.isEnabled("measure.compare"));
    QVERIFY(commands.trigger("measure.compare"));
    QVERIFY(compare.active());
    QVERIFY(compare.ready());
    QCOMPARE(compare.aUuid(), m);
    QCOMPARE(compare.bUuid(), s1);
    QVERIFY(compare.prompt().isEmpty());

    // two snapshots: the newer is A, whichever row is higher
    QVERIFY(traces.move(traces.rowOf(s2), traces.rowOf(s1)));
    traces.select(traces.rowOf(s1));
    traces.select(traces.rowOf(s2), TracesViewModel::Toggle);
    compare.start();
    QCOMPARE(compare.aUuid(), s2);
    QCOMPARE(compare.bUuid(), s1);
    compare.swap();
    QCOMPARE(compare.aUuid(), s1);
    QCOMPARE(compare.bUuid(), s2);
    // choosing B's trace for A swaps them
    compare.setA(compare.b());
    QCOMPARE(compare.aUuid(), s2);
    QCOMPARE(compare.bUuid(), s1);

    // one selected: Compare opens and asks
    traces.select(traces.rowOf(s1));
    compare.start();
    QVERIFY(compare.active());
    QVERIFY(!compare.ready());
    QCOMPARE(compare.a(), -1);
    QCOMPARE(compare.prompt(),
             QString("Choose the two traces to compare: A, the one after a change, and B, the one before."));
    compare.setA(0);
    compare.setB(1);
    QVERIFY(compare.ready());

    // a trace that goes leaves its place empty
    traces.remove({traces.rowOf(compare.bUuid())});
    QVERIFY(!compare.ready());
    QVERIFY(compare.bUuid().isNull());
    compare.done();
    QVERIFY(!compare.active());
}

// §8: every other trace dimmed to 35 %, not hidden; Before shows B only
// and After A only, of the two; Done puts everything back.
void TestViewModels::compareDimsAndHides()
{
    auto &traces = *m_app->traces();
    auto &compare = *m_app->compare();
    const int live = traces.addMeasurement(config(1, 0));
    traces.addMeasurement(config(2, 0));
    const int s1 = traces.storeSnapshot(live);
    const QUuid a = traces.uuidAt(live), b = traces.uuidAt(s1), other = traces.uuidAt(1);
    auto chart = [&traces](const QUuid &uuid) {
        for (auto *chart : traces.chartTraces()) {
            if (chart->source()->uuid() == uuid) {
                return chart;
            }
        }
        return static_cast<Charts::ChartTrace *>(nullptr);
    };
    traces.select(traces.rowOf(a));
    traces.select(traces.rowOf(b), TracesViewModel::Toggle);
    compare.start();
    QCOMPARE(chart(a)->color().alphaF(), 1.f);
    QCOMPARE(chart(b)->color().alphaF(), 1.f);
    // Within one step of QColor's 16-bit alpha (1/65535): 0.35 is kept as
    // 22937/65535, which reads 0.3499962.
    QVERIFY(std::abs(chart(other)->color().alphaF() - TracesViewModel::DIMMED) <= 1.0 / 65535);
    QVERIFY(chart(other)->visible());

    QVERIFY(m_app->commands()->trigger("compare.show"));   // B: Before
    QCOMPARE(compare.show(), static_cast<int>(CompareViewModel::Before));
    QVERIFY(!chart(a)->visible());
    QVERIFY(chart(b)->visible());
    compare.cycleShow();                                   // After
    QVERIFY(chart(a)->visible());
    QVERIFY(!chart(b)->visible());
    compare.cycleShow();                                   // Both
    QVERIFY(chart(a)->visible() && chart(b)->visible());

    compare.setShow(CompareViewModel::After);
    compare.done();
    for (const auto &uuid : {a, b, other}) {
        QVERIFY(chart(uuid)->visible());
        QCOMPARE(chart(uuid)->color().alphaF(), 1.f);
    }
    QVERIFY(!m_app->commands()->isEnabled("compare.show"));
}

// §8: the difference is the engine's Union, Subtract in the dB type (the
// operation tst_union checks), A first; its plot has one trace while it is
// shown. "Keep difference as a trace" adds it to the panel as an undo step.
void TestViewModels::compareDifference()
{
    auto &traces = *m_app->traces();
    auto &compare = *m_app->compare();
    const int live = traces.addMeasurement(config(1, 0));
    const int s1 = traces.storeSnapshot(live);
    const QUuid a = traces.uuidAt(live), b = traces.uuidAt(s1);
    QVERIFY(compare.differenceTraces().isEmpty());
    traces.select(traces.rowOf(a));
    traces.select(traces.rowOf(b), TracesViewModel::Toggle);
    compare.start();

    const Union *difference = compare.difference();
    QCOMPARE(difference->operation(), Union::Subtract);
    QCOMPARE(difference->type(), Union::dB);
    QCOMPARE(difference->getSource(0)->uuid(), a);
    QCOMPARE(difference->getSource(1)->uuid(), b);
    QVERIFY(difference->active());
    QCOMPARE(compare.differenceTraces().size(), 1);
    QCOMPARE(compare.differenceTraces().first()->name(), QString("Difference A \u2212 B"));
    compare.setDifferenceColor(QColor("#efefef"));
    QCOMPARE(compare.differenceTraces().first()->color(), QColor("#efefef"));
    QVERIFY(!traces.chartTraces().contains(compare.differenceTraces().first()));   // not a panel trace

    compare.swap();
    QCOMPARE(difference->getSource(0)->uuid(), b);
    compare.swap();
    compare.setShowDifference(false);
    QVERIFY(compare.differenceTraces().isEmpty());
    QVERIFY(!difference->active());
    compare.setShowDifference(true);

    m_app->undo()->clear();
    const int kept = compare.keepDifference();
    QVERIFY(kept >= 0);
    QCOMPARE(traces.kind(kept), TracesViewModel::Difference);
    QCOMPARE(name(traces, kept), QString("Difference 1"));
    const auto *keptUnion = qobject_cast<Union *>(traces.source(kept).get());
    QVERIFY(keptUnion);
    QVERIFY(keptUnion != difference);
    QCOMPARE(keptUnion->operation(), Union::Subtract);
    QCOMPARE(keptUnion->type(), Union::dB);
    QCOMPARE(keptUnion->getSource(0)->uuid(), a);
    QCOMPARE(keptUnion->getSource(1)->uuid(), b);
    QCOMPARE(m_app->undo()->undoText(), QString("Undo Add 'Difference 1'"));
    // the kept trace is a candidate too, and Compare carries on
    QVERIFY(compare.candidates().contains("Difference 1"));
    QVERIFY(compare.active() && compare.ready());
    m_app->undo()->undo();
    QCOMPARE(traces.rowOf(keptUnion->uuid()), -1);

    compare.done();
    QVERIFY(compare.differenceTraces().isEmpty());
    QVERIFY(!difference->active());
}

// D63, the effect, in real time on the plain mic: flat at 0 dB, its 48
// samples of delay matched. 3 s of measuring in silence, then Play at
// -20 dBFS (a 2 s fade); 4 s after the fade ends, past Long's settle time
// at Balanced (3.06 s, averagingSettleTimes), every 1/3-octave band from
// 100 Hz to 10 kHz reads 0 dB.
//
// Tolerance 0.5 dB, as tst_setupflow's transfer function after Setup: the
// settling left is 1 % (0.09 dB), and the mic's noise, 40 dB under the
// signal, moves a band by about 0.1 dB (tst_simulated); with the reset the
// worst band read 0.13 to 0.26 dB in six runs here, one under ASan.
// Without it, most bands read within 0.3 dB but two have no dB value: after
// the fade's first frames, where the reference is still under the mic's
// noise and the ratios are large, the low-pass filter undershoots, and two
// bins' averages are still below zero (-5.1 at 5.5 kHz), so the bands at
// 5.4 and 8.5 kHz read NaN.
void TestViewModels::playResetsAveragesAfterItsFade()
{
    m_app.reset();
    m_app = makeApp(m_dir->path(), plainMic());
    auto &traces = *m_app->traces();
    auto mic = config(1, 0);
    mic.delay = 48;
    const int row = traces.addMeasurement(mic);
    traces.startAll();
    QTest::qWait(3000);

    auto &generator = *m_app->generator();
    generator.setDeviceId(DEVICE);
    generator.setOutputChannels({0});
    generator.setLevel(-20);
    QSignalSpy finished(&generator, &GeneratorViewModel::fadeInFinished);
    generator.play();
    QVERIFY(finished.wait(4000));
    QTest::qWait(4000);

    const auto source = traces.source(row);
    std::vector<Analysis::Band> bands;
    source->lock();
    Analysis::bandLevels(source, 3, Analysis::BandQuantity::Magnitude, bands);
    source->unlock();
    float worst = 0, worstAt = 0;
    int checked = 0;
    for (const auto &band : bands) {
        if (band.centre < 100 || band.centre > 10000) {
            continue;
        }
        ++checked;
        if (!(std::abs(band.value) <= std::abs(worst))) {
            worst = band.value;
            worstAt = band.centre;
        }
    }
    qInfo("worst band %.3f dB at %.0f Hz", double(worst), double(worstAt));
    QVERIFY(checked >= 19);
    QVERIFY2(std::abs(worst) <= 0.5f, qPrintable(QString("%1 dB at %2 Hz").arg(worst).arg(worstAt)));
    generator.stop();
    traces.stopAll();
}

// §6, the "Tune a system" path, on the plain mic (no filter): levels then
// follow from the generator level alone.
//
// Room noise: the mic's own pink noise at -60 dBFS RMS. One second of it
// on the slow meter has a standard deviation of 0.27 dB (tst_inputmonitor,
// levelsOfThePinkReference); tolerance 1.1 dB, 4 sigma.
//
// At the start level, -40: the signal reads about -55.8 dBFS slow, the
// total -54.4, 5.6 dB above the room: "Too quiet" (3 to 10 dB). Seven
// presses of Louder (+21 dB, level -19): the signal -34.8, 25.2 dB above
// the room, peak near -23: "Good" (20 dB or more, peak under -3). Each
// margin to a threshold is at least 2.6 dB; the difference of two 1 s
// readings has a standard deviation of 0.4 dB, so 6.5 sigma.
//
// The delay: 48 samples, within one sample (PLAN.md's criterion; see
// findDelayOnTheLoopback).
void TestViewModels::setupTuneSystem()
{
    m_app.reset();
    m_app = makeApp(m_dir->path(), plainMic());
    auto &setup = *m_app->setup();
    QSignalSpy finished(&setup, &SetupViewModel::finished);

    m_app->startUp();   // first launch
    QVERIFY(setup.isOpen());
    QVERIFY(setup.firstRun());
    QCOMPARE(setup.step(), 0);
    QCOMPARE(setup.mode(), static_cast<int>(SetupViewModel::TuneSystem));
    QCOMPARE(setup.stepNumbers(), (QList<int>{1, 2, 3, 4, 5}));
    setup.next();

    // ① interface
    QCOMPARE(setup.step(), 1);
    QVERIFY(!setup.canSkip());
    setup.setDeviceId(DEVICE);
    QVERIFY(setup.canGoNext());
    QVERIFY(setup.sampleRates().size() >= 3);
    QCOMPARE(setup.sampleRate(), 48000);
    setup.next();

    // ② channels: Mic on In 2, the loopback on In 1, the signal on Out 1
    QCOMPARE(setup.step(), 2);
    QCOMPARE(setup.inputNames().size(), 2);
    setup.setMicChannel(1);
    setup.setReferenceChannel(0);
    setup.setOutputs({true, false});
    QCOMPARE(setup.channelsError(), QString());
    setup.setReferenceChannel(1);   // the same input twice
    QVERIFY(!setup.channelsError().isEmpty());
    QVERIFY(!setup.canGoNext());
    setup.setReferenceChannel(0);
    QVERIFY(setup.canGoNext());
    setup.next();
    QCOMPARE(m_app->traces()->liveCount(), 1);
    QCOMPARE(m_app->traces()->measurement(0)->dataChanel(), 1u);
    QCOMPARE(m_app->traces()->measurement(0)->referenceChanel(), 0u);
    QCOMPARE(m_app->generator()->outputChannels(), QList<int>{0});

    // ③ level: two quiet seconds for the room noise, then the signal
    QCOMPARE(setup.step(), 3);
    QVERIFY(setup.listening());
    QVERIFY(!m_app->generator()->playing());
    QTRY_VERIFY_WITH_TIMEOUT(!setup.listening(), 4000);
    qInfo().noquote() << "room noise" << setup.roomNoise() << "dBFS";
    QVERIFY2(std::abs(setup.roomNoise() - -60.0) <= 1.1, qPrintable(QString::number(setup.roomNoise())));
    QVERIFY(m_app->generator()->playing());
    QCOMPARE(m_app->generator()->level(), SetupViewModel::START_LEVEL);
    // the fade (1 s), then a full slow window
    QTest::qWait(2500);
    // for the log: how far each reading is from its threshold
    auto levels = [&setup, this]() {
        const auto mic = m_app->context().inputMonitor().level(1);
        return QStringLiteral("mic slow %1 peak %2 dBFS, %3 dB above the room; reference peak %4 dBFS")
            .arg(mic.slow, 0, 'f', 2)
            .arg(mic.peak, 0, 'f', 2)
            .arg(SetupThresholds::aboveRoomNoise(mic.slow, setup.roomNoise()), 0, 'f', 2)
            .arg(setup.referencePeak(), 0, 'f', 2);
    };
    qInfo().noquote() << "level -40:" << levels();
    QCOMPARE(setup.micStatus(), static_cast<int>(SetupViewModel::Warning));
    QCOMPARE(setup.micMessage(), QString("Too quiet. Turn up the test signal or the amp, or move the mic closer."));
    QCOMPARE(setup.referenceStatus(), static_cast<int>(SetupViewModel::Good));

    for (int i = 0; i < 7; ++i) {
        m_app->generator()->louder();
    }
    QCOMPARE(m_app->generator()->level(), -19.0);
    QTest::qWait(2500);
    qInfo().noquote() << "level -19:" << levels();
    QVERIFY2(setup.micStatus() == SetupViewModel::Good, qPrintable(setup.micMessage()));
    QVERIFY(setup.micMessage().startsWith("Good — "));
    QCOMPARE(setup.referenceStatus(), static_cast<int>(SetupViewModel::Good));
    setup.next();

    // ④ delay
    QCOMPARE(setup.step(), 4);
    QVERIFY(setup.finding());
    QVERIFY(!setup.canGoNext());
    QVERIFY(m_app->generator()->playing());
    QTRY_VERIFY_WITH_TIMEOUT(!setup.finding(), SetupViewModel::DELAY_START + TracesViewModel::FIND_DELAY_CHECK + 3000);
    QVERIFY2(setup.clearPeak(), qPrintable(setup.delayMessage()));
    QVERIFY2(std::abs(setup.delaySamples() - 48) <= 1, qPrintable(QString::number(setup.delaySamples())));
    QVERIFY(setup.distanceText().startsWith(QString("≈ ")));
    setup.next();

    // ⑤ save; the signal stops outside steps 3 and 4
    QCOMPARE(setup.step(), 5);
    QVERIFY(!m_app->generator()->playing());
    QCOMPARE(setup.nextText(), QString("Finish"));
    QCOMPARE(setup.presetName(), m_app->inputs()->nameOf(DEVICE));
    setup.setPresetName("Test rig");
    setup.next();

    QCOMPARE(finished.count(), 1);
    QVERIFY(!setup.isOpen());
    QVERIFY(m_app->settings().setupDone());
    QCOMPARE(m_app->settings().startupPreset(), QString("Test rig"));
    QVERIFY(m_app->presets().contains(PresetStore::IO, "Test rig"));
    const auto preset = m_app->presets().load(PresetStore::IO, "Test rig");
    QCOMPARE(preset.value("deviceId").toString(), DEVICE);
    QCOMPARE(preset.value("micChannel").toInt(), 1);
    QCOMPARE(preset.value("referenceChannel").toInt(), 0);
    QCOMPARE(preset.value("measureOnly").toBool(), false);
    QCOMPARE(preset.value("outputs").toArray(), QJsonArray{0});
    QVERIFY(std::abs(preset.value("delay").toInt() - 48) <= 1);
    // §13: not calibrated yet, so 0 dB, and no reference gain
    QCOMPARE(preset.value("gain").toDouble(), 0.0);
    QCOMPARE(preset.value("offset").toDouble(), 0.0);
    QCOMPARE(m_app->layout()->layout(), static_cast<int>(LayoutViewModel::TransferFunction));
    QVERIFY(m_app->traces()->measuring());
    // It was playing in step 4, so it plays again (§6.5, D49).
    QVERIFY(m_app->generator()->playing());
    QCOMPARE(m_app->generator()->level(), -19.0);

    // The preset applies at the next start, onto a fresh session.
    m_app->traces()->clear();
    QVERIFY(m_app->presetsViewModel()->loadIo("Test rig"));
    QCOMPARE(m_app->traces()->liveCount(), 1);
    QCOMPARE(m_app->traces()->measurement(0)->dataChanel(), 1u);
    QVERIFY(std::abs(m_app->traces()->measurement(0)->delay() - 48) <= 1);
}

// §6, "Just measure": no reference, no test signal, no delay step.
// DESIGN.md §6.1: "Test signal to" starts at Same interface. The generator
// starts on the system's default output, which is no choice of the user's:
// on a computer with speakers, picking the interface must send the test
// signal to the interface, not the speakers (macOS CI, whose runners have
// audio devices, found it). An output chosen in Setup is kept when Setup
// opens again on the measurement it made.
void TestViewModels::setupSignalFollowsTheInterface()
{
    QTemporaryDir dir;
    auto app = makeApp(dir.path(), plainMic());
    app->context().audio().addPlugin(QSharedPointer<BuiltInPlugin>::create());
    auto &setup = *app->setup();
    QTRY_VERIFY(setup.outputDevices()->indexOf(BuiltInPlugin::SPEAKERS) >= 0);
    app->generator()->setDeviceId(BuiltInPlugin::SPEAKERS);   // where it starts on a computer

    app->startUp();   // first launch
    QVERIFY(setup.isOpen());
    QCOMPARE(setup.outputDeviceId(), QString());   // Same interface
    setup.next();
    setup.setDeviceId(DEVICE);
    QCOMPARE(setup.outputDeviceId(), QString());
    setup.next();
    setup.setMicChannel(1);
    setup.setReferenceChannel(0);
    setup.setOutputs({true, false});
    setup.next();   // ② applies the channels and the output
    QCOMPARE(setup.step(), 3);
    QCOMPARE(app->generator()->deviceId(), DEVICE);
    QCOMPARE(app->generator()->outputChannels(), QList<int>{0});
    setup.close();

    // the speakers, chosen this time, for the measurement Setup made
    setup.start();   // again: at ① (§6)
    QCOMPARE(setup.step(), 1);
    QCOMPARE(setup.deviceId(), DEVICE);
    QCOMPARE(setup.outputDeviceId(), QString());
    setup.setOutputDeviceId(BuiltInPlugin::SPEAKERS);
    setup.next();
    setup.setOutputs({false, true});
    setup.next();
    QCOMPARE(setup.step(), 3);
    QCOMPARE(app->generator()->deviceId(), BuiltInPlugin::SPEAKERS);
    QCOMPARE(app->generator()->outputChannels(), QList<int>{1});
    setup.close();

    setup.start();
    QCOMPARE(setup.deviceId(), DEVICE);
    QCOMPARE(setup.outputDeviceId(), BuiltInPlugin::SPEAKERS);
    QCOMPARE(setup.outputs(), (QVariantList{false, true}));
    setup.close();
}

void TestViewModels::setupMeasureOnly()
{
    auto &setup = *m_app->setup();
    QVERIFY(m_app->presets().save(PresetStore::IO, m_app->inputs()->nameOf(DEVICE), QJsonObject{{"deviceId", DEVICE}}));
    m_app->startUp();
    QCOMPARE(setup.step(), 0);
    setup.setMode(SetupViewModel::MeasureOnly);
    QCOMPARE(setup.stepNumbers(), (QList<int>{1, 2, 3, 5}));
    QCOMPARE(setup.stepNames(), (QStringList{"Interface", "Mic", "Level", "Save"}));
    setup.next();
    setup.setDeviceId(DEVICE);
    setup.next();
    QCOMPARE(setup.step(), 2);
    setup.setMicChannel(4);
    QCOMPARE(setup.channelsError(), QString());
    setup.next();

    QCOMPARE(setup.step(), 3);
    QTRY_VERIFY_WITH_TIMEOUT(!setup.listening(), 4000);
    QTest::qWait(300);
    QVERIFY(!m_app->generator()->playing());
    QCOMPARE(setup.micStatus(), -1);   // the room level only
    QVERIFY(std::isfinite(setup.roomNoise()));
    setup.next();

    QCOMPARE(setup.step(), 5);   // no delay step
    QCOMPARE(setup.presetName(), m_app->inputs()->nameOf(DEVICE) + " (2)");   // taken, see above
    setup.next();
    QVERIFY(!setup.isOpen());
    QCOMPARE(m_app->traces()->liveCount(), 1);
    QVERIFY(m_app->traces()->isRtaOnly(0));
    QCOMPARE(m_app->traces()->measurement(0)->dataChanel(), 4u);
    QCOMPARE(m_app->layout()->layout(), static_cast<int>(LayoutViewModel::RtaSpl));
    QVERIFY(!m_app->generator()->playing());
    const auto preset = m_app->presets().load(PresetStore::IO, m_app->settings().startupPreset());
    QCOMPARE(preset.value("measureOnly").toBool(), true);
}

QTEST_MAIN(TestViewModels)
#include "tst_viewmodels.moc"
