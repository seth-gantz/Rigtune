// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The SPL panel and Calibrate SPL (DESIGN.md §7, §16.2, D68) through
 *  SplViewModel: which meter each tile reads, how it writes the number,
 *  Leq, peak hold and limits, the measurement it follows, when it counts
 *  as calibrated, the steady-reading rule, and calibration as one undo
 *  step.
 *
 *  The meter values are the engine's (engine/analysis/levels, tested in
 *  tst_levels); here they are compared with the engine's own result for
 *  the same source and selection, so the comparisons are exact: the view
 *  model must pass the engine's float through untouched. The fake source
 *  gives a different, exactly representable level for every curve, time
 *  and kind, so reading the wrong meter fails.
 *
 *  Only calibrateIsOneUndoStep runs audio: the simulated interface for
 *  about a second, to give the measurement a real level before it stops.
 */
#include <cmath>
#include <memory>

#include <QDir>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "abstract/source.h"
#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "source/measurement.h"

#include "persistence/settings.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/bannerviewmodel.h"
#include "viewmodels/commandregistry.h"
#include "viewmodels/layoutviewmodel.h"
#include "viewmodels/splviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/undoviewmodel.h"

using audio::SimulatedPlugin;
using audio::SimulatedSignal;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;
const QString MINUS = QStringLiteral("\u2212");

// tst_levels' fake: level -40 - 4 * curve - time (Fast 0, Slow 1), peak
// 10 dB above, all exact in float.
class FakeSource : public Abstract::Source
{
public:
    FakeSource() : Abstract::Source(nullptr)
    {
        setName(QStringLiteral("Fake"));
    }

    float level(const Weighting::Curve curve, const Meter::Time time) const override
    {
        return -40.f - 4.f * curve - time + m_shift;
    }
    float peak(const Weighting::Curve curve, const Meter::Time time) const override
    {
        return level(curve, time) + 10.f;
    }
    float referenceLevel() const override
    {
        return m_reference;
    }
    Shared::Source clone() const override
    {
        return {};
    }

    float m_reference = -10.f;
    float m_shift = 0.f;
};

std::unique_ptr<AppViewModel> makeApp(const QString &folder)
{
    AppViewModel::Options options;
    options.settingsPath = QDir(folder).filePath(QStringLiteral("settings.ini"));
    options.dataFolder = QDir(folder).filePath(QStringLiteral("data"));
    auto app = std::make_unique<AppViewModel>(options);
    // one plain mic: the delayed loopback plus pink noise at -60 dBFS RMS
    std::vector<SimulatedSignal::Mic> mics{{"Plain mic", 48, 1, 0.01, {}}};
    app->context().audio().addPlugin(
        QSharedPointer<SimulatedPlugin>::create(std::move(mics), 48000, 1, /*loopback*/ true));
    return app;
}

MeasurementConfig config(unsigned int mic, int reference)
{
    MeasurementConfig config;
    config.deviceId = DEVICE;
    config.micChannel = mic;
    config.referenceChannel = reference;
    return config;
}

QStringList titles(const SplViewModel &spl)
{
    QStringList list;
    for (int i = 0; i < spl.rowCount(); ++i) {
        list << spl.data(spl.index(i), SplViewModel::TitleRole).toString();
    }
    return list;
}

QVariant role(const SplViewModel &spl, int row, int role)
{
    return spl.data(spl.index(row), role);
}

// Both NaN, or the same float.
bool same(float a, float b)
{
    return (std::isnan(a) && std::isnan(b)) || a == b;
}

// What Measurement::gain() reads after setGain(dB): the gain is kept
// linear, so the dB value goes through pow() and log10() in float, as
// Meta::Measurement writes them.
float gainAfterSetting(float dB)
{
    const auto linear = static_cast<float>(std::pow(10, dB / 20.f));
    return 20 * std::log10(linear);
}

} // namespace

class TestSpl : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void defaultTiles();
    void tilesKeptInSettings();
    void damagedSettingsGiveDefaults();
    void valuesComeFromTheEngine_data();
    void valuesComeFromTheEngine();
    void titles_data();
    void titles();
    void textAsOsm_data();
    void textAsOsm();
    void thdnInPercent();
    void units();
    void leqMatchesTheEngineMeter();
    void holdAndReset();
    void limits();
    void followsTheCurrentLiveMeasurement();
    void calibratedMeansGainSet();
    void gainChangeRestartsLeqAndHolds();
    void steadyReading();
    void startCalibrationStartsTheMeasurement();
    void bannerAndCommand();
    void calibrateIsOneUndoStep();

private:
    SplViewModel &spl()
    {
        return *m_app->spl();
    }
    TracesViewModel &traces()
    {
        return *m_app->traces();
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppViewModel> m_app;
};

void TestSpl::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_app = makeApp(m_dir->path());
}

void TestSpl::cleanup()
{
    m_app.reset();
    m_dir.reset();
}

// §7's four tiles, then OSM-like extras up to eight; the count stays in 1-8.
void TestSpl::defaultTiles()
{
    QCOMPARE(spl().rowCount(), 4);
    QCOMPARE(::titles(spl()), QStringList({"LAeq 10 min", "LA Fast", "LCpeak Fast (max)", "LCeq 10 min"}));

    QSignalSpy count(&spl(), &SplViewModel::tileCountChanged);
    spl().setTileCount(8);
    QCOMPARE(count.count(), 1);
    QCOMPARE(::titles(spl()), QStringList({"LAeq 10 min", "LA Fast", "LCpeak Fast (max)", "LCeq 10 min", "LA Slow",
                                           "LZpeak Fast", "Crest factor A Fast", "Time"}));
    spl().setTileCount(99);
    QCOMPARE(spl().rowCount(), SplViewModel::MAX_TILES);
    spl().setTileCount(0);
    QCOMPARE(spl().rowCount(), SplViewModel::MIN_TILES);
    QCOMPARE(::titles(spl()), QStringList({"LAeq 10 min"}));
}

// Tiles and limits are a preference (D68): a new window shows the same.
void TestSpl::tilesKeptInSettings()
{
    spl().setTileCount(5);
    spl().setTile(1, SplViewModel::Peak, SplViewModel::CurveZ, SplViewModel::Slow, 10, true);
    spl().setTile(3, SplViewModel::Leq, SplViewModel::CurveB, SplViewModel::Fast, 120, false);
    spl().setLimit(1, true, 100.5);
    const auto before = ::titles(spl());

    m_app.reset();
    m_app = makeApp(m_dir->path());
    QCOMPARE(::titles(spl()), before);
    QCOMPARE(before.at(1), QString("LZpeak Slow (max)"));
    QCOMPARE(before.at(3), QString("LBeq 120 min"));
    QCOMPARE(role(spl(), 1, SplViewModel::LimitOnRole).toBool(), true);
    QCOMPARE(role(spl(), 1, SplViewModel::LimitRole).toDouble(), 100.5);
    QCOMPARE(role(spl(), 0, SplViewModel::LimitOnRole).toBool(), false);
}

// Settings someone edited by hand: what cannot be read gives the defaults,
// values out of range are clamped, and a hold where none applies is off.
void TestSpl::damagedSettingsGiveDefaults()
{
    const auto path = QDir(m_dir->path()).filePath(QStringLiteral("settings.ini"));
    m_app.reset();
    {
        QSettings settings(path, QSettings::IniFormat);
        settings.setValue("view/splTiles", "not json");
    }
    m_app = makeApp(m_dir->path());
    QCOMPARE(::titles(spl()), QStringList({"LAeq 10 min", "LA Fast", "LCpeak Fast (max)", "LCeq 10 min"}));

    m_app.reset();
    {
        QSettings settings(path, QSettings::IniFormat);
        settings.setValue("view/splTiles", R"([{"quantity":99,"curve":-3,"time":7},)"
                                           R"({"quantity":4,"leqMinutes":7},)"
                                           R"({"quantity":3,"hold":true}])");
    }
    m_app = makeApp(m_dir->path());
    QCOMPARE(::titles(spl()), QStringList({"Time", "LAeq 10 min", "THD+N"}));
    QCOMPARE(role(spl(), 2, SplViewModel::HoldRole).toBool(), false);
}

void TestSpl::valuesComeFromTheEngine_data()
{
    QTest::addColumn<int>("quantity");
    QTest::addColumn<int>("curve");
    QTest::addColumn<int>("time");
    QTest::addColumn<int>("engineQuantity");
    QTest::addColumn<int>("engineCurve");
    QTest::addColumn<int>("engineTime");

    using Q = SplViewModel::Quantity;
    using E = Analysis::LevelQuantity;
    const QList<std::pair<Q, E>> dB{{SplViewModel::Rms, E::RMS}, {SplViewModel::Peak, E::Peak},
                                    {SplViewModel::Crest, E::Crest}};
    const QList<std::pair<SplViewModel::Curve, Weighting::Curve>> curves{
        {SplViewModel::CurveA, Weighting::A},
        {SplViewModel::CurveB, Weighting::B},
        {SplViewModel::CurveC, Weighting::C},
        {SplViewModel::CurveZ, Weighting::Z}};
    const QList<std::pair<SplViewModel::Time, Meter::Time>> times{{SplViewModel::Fast, Meter::Fast},
                                                                  {SplViewModel::Slow, Meter::Slow}};
    for (const auto &[quantity, engine] : dB) {
        for (const auto &[curve, weighting] : curves) {
            for (const auto &[time, meter] : times) {
                const auto name = SplViewModel::titleOf({quantity, curve, time});
                QTest::newRow(qPrintable(name)) << int(quantity) << int(curve) << int(time) << int(engine)
                                                << int(weighting) << int(meter);
            }
        }
    }
    // THD+N reads Z Slow, Gain Z Slow against the reference: the tile's
    // curve and time do not matter
    QTest::newRow("THD+N") << int(SplViewModel::Thdn) << int(SplViewModel::CurveA) << int(SplViewModel::Fast)
                           << int(E::THDN) << int(Weighting::A) << int(Meter::Fast);
    QTest::newRow("Gain") << int(SplViewModel::Gain) << int(SplViewModel::CurveC) << int(SplViewModel::Fast)
                          << int(E::Gain) << int(Weighting::C) << int(Meter::Fast);
    // NaN: the fake is not a Measurement
    QTest::newRow("Delay") << int(SplViewModel::Delay) << int(SplViewModel::CurveA) << int(SplViewModel::Fast)
                           << int(E::Delay) << int(Weighting::A) << int(Meter::Fast);
}

// Each tile shows the engine's value for its meter, in dBFS until the
// source is calibrated (the fake never is).
void TestSpl::valuesComeFromTheEngine()
{
    QFETCH(int, quantity);
    QFETCH(int, curve);
    QFETCH(int, time);
    QFETCH(int, engineQuantity);
    QFETCH(int, engineCurve);
    QFETCH(int, engineTime);

    auto source = std::make_shared<FakeSource>();
    spl().setSource(Shared::Source(source));
    QVERIFY(!spl().calibrated());
    spl().setTile(0, quantity, curve, time, 10, false);
    spl().update();

    Analysis::LevelSelection selection;
    selection.quantity = static_cast<Analysis::LevelQuantity>(engineQuantity);
    selection.curve = static_cast<Weighting::Curve>(engineCurve);
    selection.time = static_cast<Meter::Time>(engineTime);
    selection.scale = Analysis::LevelScale::dBFS;
    const float expected = Analysis::currentLevel(*source, selection);
    QVERIFY2(same(spl().value(0), expected), qPrintable(QString("%1 against %2").arg(spl().value(0)).arg(expected)));
    if (engineQuantity == int(Analysis::LevelQuantity::Delay)) {
        QVERIFY(std::isnan(expected));
    } else {
        QVERIFY(std::isfinite(expected));
    }

    // calibrated, the selection asks for dB SPL (applies to RMS and Peak)
    QCOMPARE(SplViewModel::selection(spl().tile(0), true).scale, Analysis::LevelScale::SPL);
    QCOMPARE(SplViewModel::selection(spl().tile(0), false).scale, Analysis::LevelScale::dBFS);
}

void TestSpl::titles_data()
{
    QTest::addColumn<int>("quantity");
    QTest::addColumn<int>("curve");
    QTest::addColumn<int>("time");
    QTest::addColumn<int>("minutes");
    QTest::addColumn<bool>("hold");
    QTest::addColumn<QString>("title");

    QTest::newRow("LA Fast") << int(SplViewModel::Rms) << int(SplViewModel::CurveA) << int(SplViewModel::Fast) << 10
                             << false << "LA Fast";
    QTest::newRow("LCpeak Slow (max)") << int(SplViewModel::Peak) << int(SplViewModel::CurveC)
                                       << int(SplViewModel::Slow) << 10 << true << "LCpeak Slow (max)";
    QTest::newRow("crest") << int(SplViewModel::Crest) << int(SplViewModel::CurveZ) << int(SplViewModel::Fast) << 10
                           << false << "Crest factor Z Fast";
    QTest::newRow("LBeq 1 min (max)") << int(SplViewModel::Leq) << int(SplViewModel::CurveB)
                                      << int(SplViewModel::Fast) << 1 << true << "LBeq 1 min (max)";
    QTest::newRow("gain (max)") << int(SplViewModel::Gain) << int(SplViewModel::CurveA) << int(SplViewModel::Fast)
                                << 10 << true << "Gain (max)";
    // D25: no hold for THD+N, Delay or the clock, so no "(max)"
    QTest::newRow("THD+N") << int(SplViewModel::Thdn) << int(SplViewModel::CurveA) << int(SplViewModel::Fast) << 10
                           << true << "THD+N";
    QTest::newRow("delay") << int(SplViewModel::Delay) << int(SplViewModel::CurveA) << int(SplViewModel::Fast) << 10
                           << true << "Delay";
    QTest::newRow("time") << int(SplViewModel::Clock) << int(SplViewModel::CurveA) << int(SplViewModel::Fast) << 10
                          << true << "Time";
}

// OSM's names (Leq as "L{curve}eq {n} min"), and the hold where it applies.
void TestSpl::titles()
{
    QFETCH(int, quantity);
    QFETCH(int, curve);
    QFETCH(int, time);
    QFETCH(int, minutes);
    QFETCH(bool, hold);
    QFETCH(QString, title);

    spl().setTile(0, quantity, curve, time, minutes, hold);
    QCOMPARE(role(spl(), 0, SplViewModel::TitleRole).toString(), title);
    const bool holdAllowed = quantity != SplViewModel::Thdn && quantity != SplViewModel::Delay
                             && quantity != SplViewModel::Clock;
    QCOMPARE(role(spl(), 0, SplViewModel::HoldRole).toBool(), hold && holdAllowed);
    QCOMPARE(role(spl(), 0, SplViewModel::HoldAllowedRole).toBool(), holdAllowed);
}

void TestSpl::textAsOsm_data()
{
    QTest::addColumn<int>("quantity");
    QTest::addColumn<float>("value");
    QTest::addColumn<QString>("text");

    // OSM: QString::arg(value, 0, 'f', 1); v2 writes the minus as U+2212
    // and never "−0.0" (D41)
    QTest::newRow("96.44") << int(SplViewModel::Rms) << 96.44f << "96.4";
    QTest::newRow("-26.26") << int(SplViewModel::Rms) << -26.26f << MINUS + "26.3";
    QTest::newRow("-0.04") << int(SplViewModel::Gain) << -0.04f << "0.0";
    QTest::newRow("crest 12.34") << int(SplViewModel::Crest) << 12.34f << "12.3";
    QTest::newRow("leq 101.96") << int(SplViewModel::Leq) << 101.96f << "102.0";
    QTest::newRow("delay 1.26 ms") << int(SplViewModel::Delay) << 1.26f << "1.3";
    QTest::newRow("no value") << int(SplViewModel::Rms) << std::numeric_limits<float>::quiet_NaN() << "—";
    QTest::newRow("silence") << int(SplViewModel::Peak) << -std::numeric_limits<float>::infinity() << MINUS + "∞";
    QTest::newRow("THD+N 2.34 %") << int(SplViewModel::Thdn) << 2.34f << "2.3";
    QTest::newRow("THD+N 0.534 %") << int(SplViewModel::Thdn) << 0.534f << "0.53";
}

void TestSpl::textAsOsm()
{
    QFETCH(int, quantity);
    QFETCH(float, value);
    QFETCH(QString, text);

    SplViewModel::Tile tile;
    tile.quantity = static_cast<SplViewModel::Quantity>(quantity);
    QCOMPARE(SplViewModel::valueText(tile, value), text);
}

// U21: OSM wrote THD+N below 1 % as `percent * 1000` with "‰", 100 times
// the value (1 % = 10 ‰). v2 writes the engine's percent, with two
// decimals below 1 %, until question 21 is answered.
void TestSpl::thdnInPercent()
{
    const float percent = 0.5f;
    const auto osm = QString("%1").arg(percent * 1000, 0, 'f', 0) + QString::fromUtf8("‰");   // meterplot.cpp
    QCOMPARE(osm, QString("500‰"));
    QCOMPARE(percent * 10, 5.f);   // what 0.5 % is in per mille

    SplViewModel::Tile tile;
    tile.quantity = SplViewModel::Thdn;
    QCOMPARE(SplViewModel::valueText(tile, percent), QString("0.50"));
    QCOMPARE(SplViewModel::unitOf(tile, false), QString("%"));
}

void TestSpl::units()
{
    SplViewModel::Tile tile;
    const QList<std::tuple<SplViewModel::Quantity, QString, QString>> rows{
        {SplViewModel::Rms, "dBFS", "dB SPL"},  {SplViewModel::Peak, "dBFS", "dB SPL"},
        {SplViewModel::Leq, "dBFS", "dB SPL"},  {SplViewModel::Crest, "dB", "dB"},
        {SplViewModel::Gain, "dB", "dB"},       {SplViewModel::Thdn, "%", "%"},
        {SplViewModel::Delay, "ms", "ms"},      {SplViewModel::Clock, "", ""}};
    for (const auto &[quantity, uncalibrated, calibrated] : rows) {
        tile.quantity = quantity;
        QCOMPARE(SplViewModel::unitOf(tile, false), uncalibrated);
        QCOMPARE(SplViewModel::unitOf(tile, true), calibrated);
    }
}

// A Leq tile is the engine's LeqMeter fed the same seconds; uncalibrated
// it reads in dBFS, the meter's dB SPL less the fixed 140 dB.
void TestSpl::leqMatchesTheEngineMeter()
{
    auto source = std::make_shared<FakeSource>();
    source->setActive(true);
    spl().setSource(Shared::Source(source));
    spl().setTile(0, SplViewModel::Leq, SplViewModel::CurveC, SplViewModel::Fast, 1, false);

    Analysis::LeqMeter meter;
    meter.setCurve(Weighting::C);
    meter.setTime(QStringLiteral("  1 min"));
    const float shifts[] = {0.f, 6.f, -3.f, 12.f, 0.5f};
    for (const float shift : shifts) {
        source->m_shift = shift;
        spl().addSecond();
        meter.addSecond(*source);
    }
    spl().update();
    QCOMPARE(spl().value(0), meter.value() - Analysis::SPL_OFFSET);

    // no seconds while the source is stopped
    source->setActive(false);
    spl().addSecond();
    spl().update();
    QCOMPARE(spl().value(0), meter.value() - Analysis::SPL_OFFSET);

    // Reset starts the Leq over
    spl().reset();
    Analysis::LeqMeter fresh;
    fresh.setCurve(Weighting::C);
    fresh.setTime(QStringLiteral("  1 min"));
    QCOMPARE(spl().value(0), fresh.value() - Analysis::SPL_OFFSET);
}

// "Maximum since reset": the largest value until Reset (or R), a new
// source, or a calibration change.
void TestSpl::holdAndReset()
{
    auto source = std::make_shared<FakeSource>();
    spl().setSource(Shared::Source(source));
    spl().setTile(0, SplViewModel::Peak, SplViewModel::CurveA, SplViewModel::Fast, 10, true);
    const float start = source->peak(Weighting::A, Meter::Fast);
    spl().update();
    QCOMPARE(spl().value(0), start);

    source->m_shift = 3;
    spl().update();
    QCOMPARE(spl().value(0), start + 3);
    source->m_shift = -5;
    spl().update();
    QCOMPARE(spl().value(0), start + 3);   // held

    spl().reset();
    QCOMPARE(spl().value(0), start - 5);

    // R resets the averages and the SPL panel (§7)
    source->m_shift = 4;
    spl().update();
    source->m_shift = 0;
    m_app->resetAverages();
    spl().update();
    QCOMPARE(spl().value(0), start);

    // another source: the hold belonged to the old one
    source->m_shift = 9;
    spl().update();
    auto other = std::make_shared<FakeSource>();
    spl().setSource(Shared::Source(other));
    QCOMPARE(spl().value(0), other->peak(Weighting::A, Meter::Fast));
}

void TestSpl::limits()
{
    auto source = std::make_shared<FakeSource>();
    spl().setSource(Shared::Source(source));
    spl().setTile(1, SplViewModel::Rms, SplViewModel::CurveA, SplViewModel::Fast, 10, false);
    spl().update();
    const float value = spl().value(1);   // -40 dBFS
    QCOMPARE(value, -40.f);

    QSignalSpy changed(&spl(), &QAbstractItemModel::dataChanged);
    spl().setLimit(1, true, -40.5);
    QCOMPARE(changed.count(), 1);
    QVERIFY(role(spl(), 1, SplViewModel::OverLimitRole).toBool());
    QCOMPARE(role(spl(), 1, SplViewModel::AccessibleRole).toString(),
             QString("LA Fast, %1 dBFS, over limit").arg(MINUS + "40.0"));

    // the limit itself is not over it
    spl().setLimit(1, true, -40);
    QVERIFY(!role(spl(), 1, SplViewModel::OverLimitRole).toBool());
    QCOMPARE(role(spl(), 1, SplViewModel::AccessibleRole).toString(), QString("LA Fast, %1 dBFS").arg(MINUS + "40.0"));

    spl().setLimit(1, false, -60);
    QVERIFY(!role(spl(), 1, SplViewModel::OverLimitRole).toBool());
}

// §7: the panel follows the current trace when it is a live measurement,
// else the first live measurement; with none it shows dashes.
void TestSpl::followsTheCurrentLiveMeasurement()
{
    QVERIFY(!spl().hasSource());
    QCOMPARE(spl().title(), QString("SPL"));

    QSignalSpy source(&spl(), &SplViewModel::sourceChanged);
    const int a = traces().addMeasurement(config(1, 0));
    const int b = traces().addMeasurement(config(1, 0));
    QVERIFY(source.count() >= 1);
    QVERIFY(spl().hasSource());

    traces().select(b);
    QCOMPARE(spl().source(), traces().source(b));
    QCOMPARE(spl().title(), "SPL — " + traces().source(b)->name());
    QCOMPARE(spl().levelTraces().size(), 1);
    QCOMPARE(spl().levelTraces().first()->source().get(), traces().source(b).get());

    // a snapshot is current: the first live measurement
    const int snapshot = traces().storeSnapshot(b);
    traces().select(snapshot);
    QCOMPARE(spl().source(), traces().source(a));

    traces().select(a);
    traces().rename(a, "Main L");
    QCOMPARE(spl().title(), QString("SPL — Main L"));
    QCOMPARE(spl().calibrationTitle(), QString("Calibrate SPL — Main L (In 2)"));

    traces().remove({traces().rowOf(traces().source(a)->uuid()), traces().rowOf(traces().source(b)->uuid())});
    QVERIFY(!spl().hasSource());
    QCOMPARE(spl().title(), QString("SPL"));
    QCOMPARE(role(spl(), 1, SplViewModel::ValueTextRole).toString(), QString("—"));
    QVERIFY(spl().levelTraces().isEmpty());
}

// D68: calibrated means the gain is not 0 dB (OSM's calibration sets it).
void TestSpl::calibratedMeansGainSet()
{
    const int row = traces().addMeasurement(config(1, 0));
    auto *measurement = traces().measurement(row);
    QVERIFY(!spl().calibrated());
    QCOMPARE(role(spl(), 1, SplViewModel::UnitRole).toString(), QString("dBFS"));

    QSignalSpy calibrated(&spl(), &SplViewModel::calibratedChanged);
    measurement->setGain(12.5f);
    QCOMPARE(calibrated.count(), 1);
    QVERIFY(spl().calibrated());
    QCOMPARE(role(spl(), 1, SplViewModel::UnitRole).toString(), QString("dB SPL"));
    QCOMPARE(SplViewModel::selection(spl().tile(1), spl().calibrated()).scale, Analysis::LevelScale::SPL);

    // the reference gain (OSM's "offset") is not a calibration
    measurement->setGain(0);
    measurement->setOffset(6);
    QVERIFY(!spl().calibrated());
    QCOMPARE(calibrated.count(), 2);
}

// D68: a new gain starts Leq and the holds over; what they held was
// measured at the old gain.
void TestSpl::gainChangeRestartsLeqAndHolds()
{
    const int row = traces().addMeasurement(config(1, 0));
    auto *measurement = traces().measurement(row);
    traces().startAll();
    QTest::qWait(1200);
    // LAeq 10 min, from §7's defaults
    QCOMPARE(spl().tile(0).quantity, SplViewModel::Leq);
    spl().addSecond();
    spl().update();
    const float leq = spl().value(0);
    QVERIFY2(std::isfinite(leq), qPrintable(QString::number(leq)));

    measurement->setGain(20);
    Analysis::LeqMeter empty;
    empty.setCurve(Weighting::A);
    empty.setTime(QStringLiteral(" 10 min"));
    QVERIFY2(same(spl().value(0), empty.value()), qPrintable(QString::number(spl().value(0))));
    // (the holds start over by the same reset(); holdAndReset checks it
    // without a live peak that moves between two reads)
    traces().stopAll();
}

// §16.2: Calibrate is offered once the reading has stayed within ±0.5 dB
// (a spread of 1 dB) for 2 s.
void TestSpl::steadyReading()
{
    const int row = traces().addMeasurement(config(1, 0));
    Q_UNUSED(row)
    QVERIFY(!spl().steady());
    QCOMPARE(spl().readingText(), QString("—"));

    for (qint64 ms = 0; ms < 2000; ms += 100) {
        spl().addReading(-26.f, ms);
        QVERIFY2(!spl().steady(), qPrintable(QString::number(ms)));
    }
    spl().addReading(-26.f, 2000);
    QVERIFY(spl().steady());
    QCOMPARE(spl().readingText(), MINUS + "26.0 dBFS");
    QCOMPARE(spl().readingFraction(), (80.0 - 26.0) / 80.0);

    // a step of 1.1 dB: not steady until the old readings are 2 s gone
    for (qint64 ms = 2100; ms <= 4000; ms += 100) {
        spl().addReading(-24.9f, ms);
        QVERIFY2(!spl().steady(), qPrintable(QString::number(ms)));
    }
    spl().addReading(-24.9f, 4100);
    QVERIFY(spl().steady());

    // a spread of exactly 1 dB is steady
    for (qint64 ms = 4200; ms <= 6100; ms += 100) {
        spl().addReading(ms % 200 ? -25.f : -24.f, ms);
    }
    QVERIFY(spl().steady());

    // no signal: not steady, and Calibrate does nothing; a silent input
    // reads a finite -3077 dBFS, and is no signal either
    for (qint64 ms = 6200; ms <= 8200; ms += 100) {
        spl().addReading(-3076.53f, ms);
    }
    QVERIFY(!spl().steady());
    QCOMPARE(spl().readingText(), QString("—"));
    spl().addReading(-std::numeric_limits<float>::infinity(), 8300);
    QVERIFY(!spl().steady());
    QCOMPARE(spl().readingText(), QString("—"));
    QCOMPARE(spl().readingFraction(), 0.0);
    const float gain = traces().measurement(0)->gain();
    QVERIFY(!spl().calibrate());
    QCOMPARE(traces().measurement(0)->gain(), gain);
    QCOMPARE(m_app->undo()->count(), 0);

    spl().stopCalibration();
    QVERIFY(!spl().steady());
}

// D68: the dialog starts the measurement, as Start does, and resumes it
// if it was paused.
void TestSpl::startCalibrationStartsTheMeasurement()
{
    const int row = traces().addMeasurement(config(1, 0));
    QVERIFY(!traces().measuring());
    spl().startCalibration();
    QVERIFY(traces().measuring());
    QVERIFY(traces().measurement(row)->active());
    spl().stopCalibration();

    traces().setPaused(row, true);
    QVERIFY(!traces().measurement(row)->active());
    spl().startCalibration();
    QVERIFY(traces().measurement(row)->active());
    QCOMPARE(traces().data(traces().index(row), TracesViewModel::PausedRole).toBool(), false);
    spl().stopCalibration();
    traces().stopAll();
}

// §7: the banner shows while the SPL panel is on screen and its
// measurement is not calibrated; Measure ▸ Calibrate SPL… needs one.
void TestSpl::bannerAndCommand()
{
    auto &banners = *m_app->banners();
    auto &commands = *m_app->commands();
    m_app->layout()->setLayout(LayoutViewModel::RtaSpl);
    QVERIFY(!banners.contains("spl"));
    QVERIFY(!commands.isEnabled("measure.calibrate"));
    QCOMPARE(commands.reason("measure.calibrate"), QString("Add a measurement first."));

    const int row = traces().addMeasurement(config(1, 0));
    QVERIFY(banners.contains("spl"));
    QVERIFY(commands.isEnabled("measure.calibrate"));

    traces().measurement(row)->setGain(3);
    QVERIFY(!banners.contains("spl"));
    traces().measurement(row)->setGain(0);
    QVERIFY(banners.contains("spl"));

    m_app->layout()->setLayout(LayoutViewModel::TransferFunction);
    QVERIFY(!banners.contains("spl"));
}

// §16.2, D68: Calibrate sets the gain as OSM's applyAutoGain() does, so
// that LA Slow reads the calibrator's level, in one undo step. It runs
// while measuring, as the dialog does: stopping clears the level meters.
void TestSpl::calibrateIsOneUndoStep()
{
    const int row = traces().addMeasurement(config(1, 0));
    auto *measurement = traces().measurement(row);
    const auto name = traces().source(row)->name();
    traces().startAll();
    // LA Slow is a 1 s average: let it fill
    QTest::qWait(1500);
    const float level = measurement->level(Weighting::A, Meter::Slow);
    QVERIFY2(level > -90 && level < -40, qPrintable(QString::number(level)));   // the mic's noise floor

    spl().setCalibratorLevel(114);
    for (qint64 ms = 0; ms <= 2000; ms += 100) {
        spl().addReading(level, ms);
    }
    QVERIFY(spl().steady());
    // the same expressions as applyAutoGain() and setGain(), and as the
    // 0 dBFS line: exact
    const float reference = 114.f - Analysis::SPL_OFFSET;
    const float expected = gainAfterSetting(reference - level + measurement->gain());
    QCOMPARE(spl().afterText(),
             QString("0 dBFS = %1 dB SPL")
                 .arg(QString::number(Analysis::SPL_OFFSET + (114.0 - Analysis::SPL_OFFSET - level), 'f', 1)));

    QSignalSpy calibrated(&spl(), &SplViewModel::calibratedChanged);
    QVERIFY(spl().calibrate());
    traces().stopAll();
    const float gain = measurement->gain();
    // applyAutoGain() read LA Slow itself, a moment after the test did, and
    // the measurement thread may have added a block in between. LA Slow of
    // this steady noise, once its 1 s window is full, moves less than
    // 0.06 dB per 100 ms (seen while writing this test); 0.1 dB covers a
    // ~10 ms block many times over, and the float rounding of setGain()'s
    // pow() and log10() (about 1e-5 dB at 50 dB) is far below it.
    QVERIFY2(std::abs(gain - expected) <= 0.1f, qPrintable(QString("%1 against %2").arg(gain).arg(expected)));
    QVERIFY(spl().calibrated());
    QCOMPARE(calibrated.count(), 1);

    auto &undo = *m_app->undo();
    QCOMPARE(undo.count(), 1);
    QCOMPARE(undo.undoText(), QString("Undo Calibrate SPL of '%1'").arg(name));
    undo.undo();
    QCOMPARE(measurement->gain(), 0.f);
    QVERIFY(!spl().calibrated());
    // redo restores the step's saved gain through setGain() once more
    undo.redo();
    QCOMPARE(measurement->gain(), gainAfterSetting(gain));
    QVERIFY(spl().calibrated());
}

QTEST_MAIN(TestSpl)
#include "tst_spl.moc"
