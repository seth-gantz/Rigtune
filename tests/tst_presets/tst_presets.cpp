// SPDX-License-Identifier: GPL-3.0-or-later
//
// Presets (DESIGN.md §13, D69): the three kinds save and load what they
// list, loading I/O and analysis presets is one undo step, layouts are
// not, damaged presets are refused, and Manage presets renames,
// duplicates, deletes, imports and exports. No audio runs: the simulated
// interface only supplies the device. Every comparison is exact: presets
// copy settings, they compute nothing.

#include <memory>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "persistence/presetstore.h"
#include "persistence/settings.h"
#include "source/measurement.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/commandregistry.h"
#include "viewmodels/generatorviewmodel.h"
#include "viewmodels/layoutviewmodel.h"
#include "viewmodels/presetsviewmodel.h"
#include "viewmodels/setupviewmodel.h"
#include "viewmodels/splviewmodel.h"
#include "viewmodels/traceviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/undoviewmodel.h"

using audio::SimulatedPlugin;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;

MeasurementConfig config(unsigned int mic, int reference)
{
    MeasurementConfig config;
    config.deviceId = DEVICE;
    config.micChannel = mic;
    config.referenceChannel = reference;
    return config;
}

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject{};
}

bool writeJson(const QString &path, const QJsonObject &object)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(object).toJson()) > 0;
}

} // namespace

class TestPresets : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void defaultIsOsmsDefaults();
    void analysisSavesAndLoads();
    void currentAnalysisComparesWhatIsUsed();
    void applyAnalysisToAll();
    void ioSavesAndLoads();
    void ioOntoANewMeasurement();
    void ioWithoutItsInterface();
    void startupPresetIsNoStep();
    void setupUsesAPresetsLevels();
    void layoutSavesAndLoads();
    void names();
    void manage();
    void importAndExport();
    void damagedPresetsAreRefused_data();
    void damagedPresetsAreRefused();
    void commands();

private:
    TracesViewModel &traces()
    {
        return *m_app->traces();
    }
    PresetsViewModel &presets()
    {
        return *m_app->presetsViewModel();
    }
    UndoViewModel &undo()
    {
        return *m_app->undo();
    }
    QString path(const QString &name) const
    {
        return QDir(m_dir->path()).filePath(name);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppViewModel> m_app;
};

void TestPresets::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    AppViewModel::Options options;
    options.settingsPath = path(QStringLiteral("settings.ini"));
    options.dataFolder = path(QStringLiteral("data"));
    m_app = std::make_unique<AppViewModel>(options);
    m_app->context().audio().addPlugin(
        QSharedPointer<SimulatedPlugin>::create(std::vector<audio::SimulatedSignal::Mic>{}, 48000, 1, true));
    QVERIFY(m_app->inputs()->indexOf(DEVICE) >= 0);
}

void TestPresets::cleanup()
{
    m_app.reset();
    m_dir.reset();
}

// §13: "Default" is OSM's defaults: what a new measurement has, and 1/12
// octave smoothing.
void TestPresets::defaultIsOsmsDefaults()
{
    const int row = traces().addMeasurement(config(1, 0));
    traces().select(row);
    const auto *measurement = traces().measurement(row);
    QVERIFY(measurement);
    QCOMPARE(m_app->layout()->smoothing(), LayoutViewModel::DEFAULT_SMOOTHING);
    QCOMPARE(PresetsViewModel::analysisOf(*measurement, m_app->layout()->smoothing()),
             PresetsViewModel::defaultAnalysis());
    QCOMPARE(presets().currentAnalysis(), QString("Default"));
    QCOMPARE(presets().analysisNames(), QStringList{"Default"});
}

void TestPresets::analysisSavesAndLoads()
{
    const int row = traces().addMeasurement(config(1, 0));
    traces().select(row);
    auto *measurement = traces().measurement(row);
    measurement->setMode(Meta::Measurement::FFT16);
    measurement->setWindowFunctionType(WindowFunction::BlackmanHarris);
    measurement->setAverageType(Meta::Measurement::FIFO);
    measurement->setAverage(16);
    measurement->setInputFilter(Meta::Measurement::A);
    m_app->layout()->setSmoothing(5);
    QCOMPARE(presets().currentAnalysis(), QString());   // Custom
    const auto custom = PresetsViewModel::analysisOf(*measurement, 5);

    QSignalSpy current(&presets(), &PresetsViewModel::currentAnalysisChanged);
    QVERIFY(presets().saveAnalysis("Long FFT"));
    QCOMPARE(presets().analysisNames(), (QStringList{"Default", "Long FFT"}));
    QCOMPARE(presets().currentAnalysis(), QString("Long FFT"));
    QVERIFY(current.count() > 0);

    current.clear();
    QVERIFY(presets().loadAnalysis("Default"));
    QVERIFY(current.count() > 0);
    QCOMPARE(PresetsViewModel::analysisOf(*measurement, m_app->layout()->smoothing()),
             PresetsViewModel::defaultAnalysis());
    QCOMPARE(presets().currentAnalysis(), QString("Default"));
    QCOMPARE(undo().undoText(), QString("Undo Load analysis preset 'Default'"));

    // Undo puts the measurement's settings back; smoothing is a view
    // setting, which undo leaves (D69).
    undo().undo();
    auto expected = custom;
    expected["smoothing"] = LayoutViewModel::DEFAULT_SMOOTHING;
    QCOMPARE(PresetsViewModel::analysisOf(*measurement, m_app->layout()->smoothing()), expected);
    undo().redo();
    QCOMPARE(PresetsViewModel::analysisOf(*measurement, m_app->layout()->smoothing()),
             PresetsViewModel::defaultAnalysis());

    QVERIFY(presets().loadAnalysis("Long FFT"));
    QCOMPARE(PresetsViewModel::analysisOf(*measurement, m_app->layout()->smoothing()), custom);
}

// The FIFO depth matters only with FIFO averaging, the low-pass frequency
// only with low-pass averaging: neither makes a preset "Custom" otherwise.
void TestPresets::currentAnalysisComparesWhatIsUsed()
{
    const int row = traces().addMeasurement(config(1, 0));
    traces().select(row);
    auto *measurement = traces().measurement(row);
    measurement->setAverage(7);   // unused with low-pass averaging
    QCOMPARE(presets().currentAnalysis(), QString("Default"));
    measurement->setFiltersFrequency(Filter::HalfHz);
    QCOMPARE(presets().currentAnalysis(), QString());

    measurement->setAverageType(Meta::Measurement::FIFO);
    measurement->setAverage(8);
    QVERIFY(presets().saveAnalysis("FIFO 8"));
    measurement->setFiltersFrequency(Filter::OneHz);   // unused with FIFO
    QCOMPARE(presets().currentAnalysis(), QString("FIFO 8"));
    measurement->setAverage(9);
    QCOMPARE(presets().currentAnalysis(), QString());

    // Of two presets with the same values, the one saved or loaded last.
    QVERIFY(presets().loadAnalysis("Default"));
    QVERIFY(presets().saveAnalysis("Same as Default"));
    QCOMPARE(presets().currentAnalysis(), QString("Same as Default"));
    QVERIFY(presets().loadAnalysis("Default"));
    QCOMPARE(presets().currentAnalysis(), QString("Default"));
    QVERIFY(presets().rename(PresetsViewModel::Analysis, "Same as Default", "Twin"));
    QVERIFY(presets().loadAnalysis("Twin"));
    QCOMPARE(presets().currentAnalysis(), QString("Twin"));
    QVERIFY(presets().remove(PresetsViewModel::Analysis, "Twin"));
    QCOMPARE(presets().currentAnalysis(), QString("Default"));

    // a snapshot has no analysis settings
    traces().select(traces().storeSnapshot(row));
    QVERIFY(!presets().hasMeasurement());
    QCOMPARE(presets().currentAnalysis(), QString());
    QVERIFY(!presets().loadAnalysis("Default"));
}

void TestPresets::applyAnalysisToAll()
{
    const int first = traces().addMeasurement(config(1, 0));
    traces().addMeasurement(config(2, 0));
    traces().addMeasurement(config(3, 0));
    const int snapshot = traces().storeSnapshot(first);
    const auto snapshotBefore = traces().source(snapshot)->toJSON();
    traces().select(first);
    auto *measurement = traces().measurement(first);
    measurement->setMode(Meta::Measurement::FFT12);
    measurement->setWindowFunctionType(WindowFunction::FlatTop);
    measurement->setAverageType(Meta::Measurement::Off);
    const auto wanted = PresetsViewModel::analysisOf(*measurement, 3);

    presets().applyAnalysisToAll();
    QCOMPARE(undo().undoText(), QString("Undo Apply analysis settings to all live measurements"));
    for (int row = 0; row < traces().rowCount(); ++row) {
        if (traces().kind(row) == TracesViewModel::Live) {
            QCOMPARE(PresetsViewModel::analysisOf(*traces().measurement(row), 3), wanted);
        }
    }
    QCOMPARE(traces().source(traces().rowOf(traces().uuidAt(snapshot)))->toJSON(), snapshotBefore);

    undo().undo();
    for (int row = 0; row < traces().rowCount(); ++row) {
        if (traces().kind(row) == TracesViewModel::Live && row != first) {
            QCOMPARE(PresetsViewModel::analysisOf(*traces().measurement(row), 3),
                     PresetsViewModel::defaultAnalysis());
        }
    }
}

// Everything §13 lists for an I/O preset goes into it and comes back,
// as one undo step.
void TestPresets::ioSavesAndLoads()
{
    const auto calibration = path("mic.cal");
    {
        QFile file(calibration);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("\"Sens Factor =-38.2dB\"\n20\t-3.5\t0\n1000\t0\t0\n20000\t4.25\t0\n");
    }
    const int row = traces().addMeasurement(config(2, 0));
    traces().select(row);
    auto *measurement = traces().measurement(row);
    measurement->setDelay(120);
    measurement->setGain(3.5f);
    measurement->setOffset(-2.f);
    QVERIFY(traces().current()->measurement()->loadCalibration(QUrl::fromLocalFile(calibration)));
    m_app->generator()->setDeviceId(DEVICE);
    m_app->generator()->setOutputChannels({1});
    // the generator's thread takes them (Generator::setChannels is queued)
    QTRY_COMPARE(m_app->generator()->outputChannels(), QList<int>{1});

    QVERIFY(presets().saveIo("Rig"));
    const auto saved = m_app->presets().load(PresetStore::IO, "Rig");
    QCOMPARE(saved.value("deviceId").toString(), DEVICE);
    QCOMPARE(saved.value("micChannel").toInt(), 2);
    QCOMPARE(saved.value("referenceChannel").toInt(), 0);
    QCOMPARE(saved.value("internalReference").toBool(), false);
    QCOMPARE(saved.value("measureOnly").toBool(), false);
    QCOMPARE(saved.value("delay").toInt(), 120);
    // the engine's own numbers: it keeps them linear, and gives them back
    // in dB through float logarithms (−2 dB reads −2.0000002)
    QCOMPARE(saved.value("gain").toDouble(), static_cast<double>(measurement->gain()));
    QCOMPARE(saved.value("offset").toDouble(), static_cast<double>(measurement->offset()));
    QCOMPARE(saved.value("calibrationFile").toString(), calibration);
    QCOMPARE(saved.value("outputs").toArray(), QJsonArray{1});
    QCOMPARE(saved.value("sampleRate").toInt(), static_cast<int>(measurement->sampleRate()));

    // what setting those numbers again gives: loading must give the same
    measurement->setGain(measurement->gain());
    measurement->setOffset(measurement->offset());
    const float gain = measurement->gain();
    const float offset = measurement->offset();

    // something else, then the preset
    undo().clear();
    measurement->setDataChanel(0);
    measurement->setReferenceChanel(1);
    measurement->setDelay(0);
    measurement->setGain(0.f);
    measurement->setOffset(0.f);
    measurement->setCalibration(false);
    m_app->generator()->setOutputChannels({0});
    QTRY_COMPARE(m_app->generator()->outputChannels(), QList<int>{0});
    const auto before = traces().traceState(measurement->uuid());

    QVERIFY(presets().loadIo("Rig"));
    QCOMPARE(measurement->dataChanel(), 2u);
    QCOMPARE(measurement->referenceChanel(), 0u);
    QCOMPARE(measurement->delay(), 120);
    QCOMPARE(measurement->gain(), gain);
    QCOMPARE(measurement->offset(), offset);
    QVERIFY(measurement->calibration());
    QTRY_COMPARE(m_app->generator()->outputChannels(), QList<int>{1});
    QCOMPARE(traces().liveCount(), 1);
    QCOMPARE(undo().undoText(), QString("Undo Load I/O preset 'Rig'"));
    const auto after = traces().traceState(measurement->uuid());

    // The test signal is not undone (§14): only the measurement.
    undo().undo();
    QVERIFY(traces().traceState(measurement->uuid()) == before);
    undo().redo();
    QVERIFY(traces().traceState(measurement->uuid()) == after);
}

void TestPresets::ioOntoANewMeasurement()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig",
                                  {{"deviceId", DEVICE}, {"micChannel", 3}, {"measureOnly", true}, {"gain", 1.25}}));
    QCOMPARE(traces().liveCount(), 0);
    QVERIFY(presets().loadIo("Rig"));
    QCOMPARE(traces().liveCount(), 1);
    QCOMPARE(traces().measurement(0)->dataChanel(), 3u);
    QVERIFY(traces().isRtaOnly(0));
    QCOMPARE(traces().measurement(0)->gain(), 1.25f);
    QCOMPARE(traces().currentIndex(), 0);
    QCOMPARE(undo().undoText(), QString("Undo Load I/O preset 'Rig'"));
    undo().undo();
    QCOMPARE(traces().liveCount(), 0);
}

// §13: a missing interface loads everything but the device, then shows
// §3's banner.
void TestPresets::ioWithoutItsInterface()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Old rig",
                                  {{"deviceId", "gone"}, {"deviceName", "Old card"}, {"micChannel", 1},
                                   {"referenceChannel", 0}, {"delay", 30}, {"offset", 4.5}}));
    const int row = traces().addMeasurement(config(2, 0));
    traces().select(row);
    QSignalSpy missing(&presets(), &PresetsViewModel::interfaceMissing);
    QVERIFY(presets().loadIo("Old rig"));
    QCOMPARE(missing.count(), 1);
    QCOMPARE(missing.at(0).at(0).toString(), QString("Old card"));
    QVERIFY(m_app->banners()->contains("device"));
    const auto *measurement = traces().measurement(row);
    QCOMPARE(measurement->deviceId(), DEVICE);
    QCOMPARE(measurement->dataChanel(), 1u);
    QCOMPARE(measurement->delay(), 30);
    QCOMPARE(measurement->offset(), 4.5f);
}

// Start-up loads the marked preset (§3) without an undo step: it isn't an
// edit, as Setup's changes aren't (D64).
void TestPresets::startupPresetIsNoStep()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig", {{"deviceId", DEVICE}, {"micChannel", 1}}));
    m_app->settings().setSetupDone(true);
    presets().setStartupPreset("Rig");
    m_app->startUp();
    QCOMPARE(traces().liveCount(), 1);
    QCOMPARE(traces().measurement(0)->dataChanel(), 1u);
    QVERIFY(!undo().canUndo());
    QVERIFY(!m_app->banners()->contains("device"));
}

// Setup ①'s "Use a saved setup" sets the gain and reference gain too
// (§13), on the measurement it makes at step ②.
void TestPresets::setupUsesAPresetsLevels()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig",
                                  {{"deviceId", DEVICE}, {"micChannel", 1}, {"measureOnly", true},
                                   {"gain", 2.5}, {"offset", -1.5}}));
    auto &setup = *m_app->setup();
    setup.start(false);
    setup.applyPreset("Rig");
    setup.next();   // ② channels
    QCOMPARE(setup.step(), 2);
    setup.next();   // ③: the measurement exists now
    setup.close();
    QCOMPARE(traces().liveCount(), 1);
    const auto *measurement = traces().measurement(0);
    QCOMPARE(measurement->dataChanel(), 1u);
    // what the engine gives for those numbers, from a second measurement
    auto *other = traces().measurement(traces().addMeasurement(config(0, 0)));
    other->setGain(2.5f);
    other->setOffset(-1.5f);
    QCOMPARE(measurement->gain(), other->gain());
    QCOMPARE(measurement->offset(), other->offset());
}

// A layout preset keeps the layout, the smoothing, the SPL tiles and what
// the plot stack passes in; loading it is navigation, not an edit (D14).
void TestPresets::layoutSavesAndLoads()
{
    auto &layout = *m_app->layout();
    auto &spl = *m_app->spl();
    layout.setCustomPlots({LayoutViewModel::Rta, LayoutViewModel::SplPanel, LayoutViewModel::LevelOverTime});
    layout.setSmoothing(1);
    spl.setTileCount(6);
    spl.setTile(0, SplViewModel::Peak, SplViewModel::CurveC, SplViewModel::Fast, 10, true);
    spl.setLimit(1, true, 101.5);
    const auto layoutJson = layout.toJson();
    const auto tiles = spl.tilesJson();
    const QVariantMap view{{"shares", QVariantList{0.5, 0.25, 0.25}}, {"frequency", QVariantList{40.0, 16000.0}}};

    QVERIFY(presets().saveLayout("Show", view));
    QCOMPARE(presets().layoutNames(), QStringList{"Show"});
    QCOMPARE(layout.presetName(), QString("Show"));

    layout.setLayout(LayoutViewModel::TransferFunction);
    QCOMPARE(layout.presetName(), QString());
    layout.setSmoothing(3);
    spl.setTilesJson({});   // the defaults
    QVERIFY(spl.tilesJson() != tiles);

    QSignalSpy restored(&presets(), &PresetsViewModel::viewStateRestored);
    QVERIFY(presets().loadLayout("Show"));
    QCOMPARE(layout.toJson(), layoutJson);
    QCOMPARE(spl.tilesJson(), tiles);
    QCOMPARE(layout.presetName(), QString("Show"));
    QCOMPARE(restored.count(), 1);
    QCOMPARE(QJsonObject::fromVariantMap(restored.at(0).at(0).toMap()), QJsonObject::fromVariantMap(view));
    QVERIFY(!undo().canUndo());
}

void TestPresets::names()
{
    QCOMPARE(presets().nameProblem(PresetsViewModel::Io, "  "), QString("Type a name."));
    QCOMPARE(presets().nameProblem(PresetsViewModel::Analysis, "default"), QString("A built-in preset has this name."));
    QCOMPARE(presets().nameProblem(PresetsViewModel::Layout, "Transfer Function"),
             QString("A built-in preset has this name."));
    QCOMPARE(presets().nameProblem(PresetsViewModel::Io, "Default"), QString());   // only analysis has it
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig", {{"deviceId", DEVICE}}));
    QVERIFY(m_app->presets().save(PresetStore::IO, "Spare", {{"deviceId", DEVICE}}));
    // saving over a preset replaces it; renaming onto one is refused
    QCOMPARE(presets().nameProblem(PresetsViewModel::Io, "Rig"), QString());
    QVERIFY(presets().exists(PresetsViewModel::Io, "Rig"));
    QCOMPARE(presets().nameProblem(PresetsViewModel::Io, "Rig", "Spare"),
             QString("A preset with this name already exists."));
    QCOMPARE(presets().nameProblem(PresetsViewModel::Io, "Spare", "Spare"), QString());
    QCOMPARE(presets().uniqueName(PresetsViewModel::Io, "Rig"), QString("Rig (2)"));
    QCOMPARE(presets().uniqueName(PresetsViewModel::Layout, "Impulse"), QString("Impulse (2)"));
    QCOMPARE(presets().suggestedName(PresetsViewModel::Analysis), QString("Analysis"));
    QCOMPARE(presets().suggestedName(PresetsViewModel::Layout), m_app->layout()->layoutName() + " (2)");
    traces().addMeasurement(config(1, 0));
    QCOMPARE(presets().suggestedName(PresetsViewModel::Io), m_app->inputs()->nameOf(DEVICE));
}

void TestPresets::manage()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig", {{"deviceId", DEVICE}}));
    QVERIFY(m_app->presets().save(PresetStore::IO, "Spare", {{"deviceId", DEVICE}}));
    presets().setStartupPreset("Rig");
    QSignalSpy changed(&presets(), &PresetsViewModel::changed);

    // Renaming the start-up preset keeps it the start-up preset.
    QVERIFY(presets().rename(PresetsViewModel::Io, "Rig", "FOH rig"));
    QCOMPARE(presets().ioNames(), (QStringList{"FOH rig", "Spare"}));
    QCOMPARE(m_app->settings().startupPreset(), QString("FOH rig"));
    QVERIFY(!presets().rename(PresetsViewModel::Io, "Spare", "FOH rig"));
    QVERIFY(!presets().rename(PresetsViewModel::Analysis, "Default", "Mine"));
    QVERIFY(changed.count() > 0);

    QCOMPARE(presets().duplicate(PresetsViewModel::Io, "Spare"), QString("Spare copy"));
    QCOMPARE(m_app->presets().load(PresetStore::IO, "Spare copy").value("deviceId").toString(), DEVICE);
    // Default can be copied, then changed
    QCOMPARE(presets().duplicate(PresetsViewModel::Analysis, "Default"), QString("Default copy"));
    QCOMPARE(presets().preset(PresetsViewModel::Analysis, "Default copy").value("mode"),
             PresetsViewModel::defaultAnalysis().value("mode"));
    QCOMPARE(presets().savedNames(PresetsViewModel::Analysis), QStringList{"Default copy"});

    // Deleting the start-up preset leaves none.
    QVERIFY(presets().remove(PresetsViewModel::Io, "FOH rig"));
    QCOMPARE(m_app->settings().startupPreset(), QString());
    QVERIFY(!presets().remove(PresetsViewModel::Analysis, "Default"));
    QVERIFY(!presets().remove(PresetsViewModel::Io, "FOH rig"));

    // a renamed or deleted layout preset is no longer the stack's
    m_app->layout()->setCustomPlots({LayoutViewModel::Rta});
    QVERIFY(presets().saveLayout("Show", {}));
    QVERIFY(presets().rename(PresetsViewModel::Layout, "Show", "Gig"));
    QCOMPARE(m_app->layout()->presetName(), QString("Gig"));
    QVERIFY(presets().remove(PresetsViewModel::Layout, "Gig"));
    QCOMPARE(m_app->layout()->presetName(), QString());
}

void TestPresets::importAndExport()
{
    QVERIFY(m_app->presets().save(PresetStore::IO, "Rig", {{"deviceId", DEVICE}, {"micChannel", 2}}));
    const auto file = QUrl::fromLocalFile(path("rig.json"));
    QVERIFY(presets().exportFile(PresetsViewModel::Io, "Rig", file));
    const auto exported = readJson(path("rig.json"));
    QCOMPARE(exported.value("kind").toString(), QString("io"));
    QCOMPARE(exported.value("name").toString(), QString("Rig"));
    QCOMPARE(exported.value("micChannel").toInt(), 2);

    QSignalSpy imported(&presets(), &PresetsViewModel::imported);
    QVERIFY(presets().importFile(file));   // the name is taken
    QCOMPARE(imported.count(), 1);
    QCOMPARE(imported.at(0).at(0).toInt(), static_cast<int>(PresetsViewModel::Io));
    QCOMPARE(imported.at(0).at(1).toString(), QString("Rig (2)"));
    QCOMPARE(m_app->presets().load(PresetStore::IO, "Rig (2)").value("micChannel").toInt(), 2);

    // Default exports, and comes back as a saved preset
    QVERIFY(presets().exportFile(PresetsViewModel::Analysis, "Default", QUrl::fromLocalFile(path("default.json"))));
    QVERIFY(presets().importFile(QUrl::fromLocalFile(path("default.json"))));
    QCOMPARE(presets().analysisNames(), (QStringList{"Default", "Default (2)"}));

    // not a preset
    QVERIFY(writeJson(path("session.json"), {{"type", "sourcelsist"}, {"list", QJsonArray{}}}));
    QSignalSpy message(&presets(), &PresetsViewModel::message);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("session.json: not a preset"));
    QVERIFY(!presets().importFile(QUrl::fromLocalFile(path("session.json"))));
    QCOMPARE(message.count(), 1);
    QCOMPARE(message.at(0).at(0).toString(), QString("session.json isn't a preset file, or it is damaged."));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("missing.json: not a preset"));
    QVERIFY(!presets().importFile(QUrl::fromLocalFile(path("missing.json"))));
}

// Values the engine would load without checking (OsmFile's rules, D69):
// refused on import and on load.
void TestPresets::damagedPresetsAreRefused_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<QJsonObject>("values");

    QTest::newRow("analysis mode") << int(PresetsViewModel::Analysis) << QJsonObject{{"mode", 42}};
    QTest::newRow("analysis window") << int(PresetsViewModel::Analysis) << QJsonObject{{"window.type", -1}};
    QTest::newRow("analysis input filter") << int(PresetsViewModel::Analysis) << QJsonObject{{"inputFilters", 6}};
    QTest::newRow("analysis FIFO depth") << int(PresetsViewModel::Analysis) << QJsonObject{{"average", 500}};
    QTest::newRow("analysis FIFO zero") << int(PresetsViewModel::Analysis) << QJsonObject{{"average", 0}};
    QTest::newRow("analysis smoothing") << int(PresetsViewModel::Analysis) << QJsonObject{{"smoothing", 6}};
    QTest::newRow("io mic") << int(PresetsViewModel::Io) << QJsonObject{{"deviceId", DEVICE}, {"micChannel", -1}};
    QTest::newRow("io reference") << int(PresetsViewModel::Io)
                                  << QJsonObject{{"deviceId", DEVICE}, {"referenceChannel", 1.5}};
    QTest::newRow("io outputs") << int(PresetsViewModel::Io)
                                << QJsonObject{{"deviceId", DEVICE}, {"outputs", QJsonArray{0, 5000}}};
    QTest::newRow("io delay") << int(PresetsViewModel::Io) << QJsonObject{{"deviceId", DEVICE}, {"delay", 96001}};
    QTest::newRow("io sample rate") << int(PresetsViewModel::Io)
                                    << QJsonObject{{"deviceId", DEVICE}, {"sampleRate", 0}};
    QTest::newRow("io gain") << int(PresetsViewModel::Io) << QJsonObject{{"deviceId", DEVICE}, {"gain", 1e9}};
    QTest::newRow("io offset") << int(PresetsViewModel::Io) << QJsonObject{{"deviceId", DEVICE}, {"offset", "x"}};
    QTest::newRow("layout") << int(PresetsViewModel::Layout) << QJsonObject{{"layout", QJsonObject{{"layout", 9}}}};
    QTest::newRow("layout smoothing") << int(PresetsViewModel::Layout)
                                      << QJsonObject{{"layout", QJsonObject{{"smoothing", -1}}}};
}

void TestPresets::damagedPresetsAreRefused()
{
    QFETCH(int, kind);
    QFETCH(QJsonObject, values);
    const int row = traces().addMeasurement(config(1, 0));
    traces().select(row);
    const auto before = traces().traceState(traces().uuidAt(row));

    QVERIFY(m_app->presets().save(PresetsViewModel::kindKey(kind), "Damaged", values));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("preset Damaged: "));
    QVERIFY(presets().preset(kind, "Damaged").isEmpty());
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("preset Damaged: "));
    QSignalSpy message(&presets(), &PresetsViewModel::message);
    const bool loaded = kind == PresetsViewModel::Io       ? presets().loadIo("Damaged")
                        : kind == PresetsViewModel::Layout ? presets().loadLayout("Damaged")
                                                           : presets().loadAnalysis("Damaged");
    QVERIFY(!loaded);
    QCOMPARE(message.count(), 1);
    QCOMPARE(message.at(0).at(0).toString(), QString("The preset Damaged is damaged."));
    QVERIFY(m_app->banners()->contains("preset"));
    QVERIFY(traces().traceState(traces().uuidAt(row)) == before);
    QVERIFY(!undo().canUndo());

    auto file = values;
    file["name"] = "Damaged";
    file["kind"] = PresetsViewModel::kindKey(kind);
    QVERIFY(writeJson(path("damaged.json"), file));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("damaged.json: "));
    QVERIFY(!presets().importFile(QUrl::fromLocalFile(path("damaged.json"))));
}

// §13's commands: View ▸ Save layout as preset…, and in the palette the
// other saves, Manage presets… and a "Load … preset: X" for each preset.
void TestPresets::commands()
{
    auto &commands = *m_app->commands();
    QVERIFY(commands.isEnabled("view.saveLayout"));
    QVERIFY(commands.isEnabled("presets.manage"));
    QVERIFY(!commands.isEnabled("presets.saveIo"));
    QCOMPARE(commands.reason("presets.saveIo"), QString("Add a measurement first."));
    QVERIFY(!commands.isEnabled("presets.saveAnalysis"));
    QCOMPARE(commands.reason("presets.saveAnalysis"), QString("Select a live measurement first."));

    QSignalSpy ui(m_app.get(), &AppViewModel::uiAction);
    QVERIFY(commands.trigger("view.saveLayout"));
    QCOMPARE(ui.takeFirst().at(0).toString(), QString("view.saveLayout"));

    traces().select(traces().addMeasurement(config(1, 0)));
    commands.refresh();
    QVERIFY(commands.isEnabled("presets.saveIo"));
    QVERIFY(commands.isEnabled("presets.saveAnalysis"));

    QVERIFY(presets().saveIo("Rig"));
    QVERIFY(presets().saveLayout("Show", {}));
    QVERIFY(presets().saveAnalysis("Quick"));
    auto texts = [&commands](const QString &query) {
        QStringList list;
        for (const auto &entry : commands.search(query)) {
            list << entry.toMap().value("text").toString();
        }
        return list;
    };
    QVERIFY(texts("Load I/O preset").contains("Load I/O preset: Rig"));
    QVERIFY(texts("Load layout preset").contains("Load layout preset: Show"));
    QVERIFY(texts("Load analysis preset").contains("Load analysis preset: Quick"));
    QVERIFY(texts("Load analysis preset").contains("Load analysis preset: Default"));

    m_app->layout()->setLayout(LayoutViewModel::Impulse);
    QVERIFY(commands.trigger("preset.layout.Show"));
    QCOMPARE(m_app->layout()->presetName(), QString("Show"));
}

QTEST_MAIN(TestPresets)
#include "tst_presets.moc"
