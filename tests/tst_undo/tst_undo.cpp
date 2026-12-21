// SPDX-License-Identifier: GPL-3.0-or-later
//
// Undo and redo (DESIGN.md §14): every undoable command undoes and redoes
// to an identical state; steps merge, are named, and end with the session.
// No audio runs: the simulated interface only supplies the device.

#include <functional>
#include <memory>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "source/measurement.h"
#include "source/stored.h"
#include "source/union.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/commandregistry.h"
#include "viewmodels/sessionviewmodel.h"
#include "viewmodels/traceviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/undoviewmodel.h"

using audio::SimulatedPlugin;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;
// The calibration rows' file, in the test's folder (set before each row).
QString calibrationFile;

MeasurementConfig config(unsigned int mic, int reference)
{
    MeasurementConfig config;
    config.deviceId = DEVICE;
    config.micChannel = mic;
    config.referenceChannel = reference;
    return config;
}

// Everything a step may change, row by row: the source as a .osm file
// keeps it (settings, colour, a snapshot's data, an average's inputs) and
// the panel's state. Selection is not part of it: undo may select.
QJsonArray state(const TracesViewModel &traces)
{
    QJsonArray rows;
    for (int row = 0; row < traces.rowCount(); ++row) {
        const auto index = traces.index(row);
        auto item = traces.source(row)->toJSON();
        item.insert("panel", QJsonObject{
            {"visible", traces.data(index, TracesViewModel::VisibleRole).toBool()},
            {"slot", traces.data(index, TracesViewModel::SlotRole).toInt()},
            {"rtaOnly", traces.data(index, TracesViewModel::RtaOnlyRole).toBool()},
            {"paused", traces.data(index, TracesViewModel::PausedRole).toBool()},
            {"section", traces.data(index, TracesViewModel::SectionRole).toString()},
            {"measuredWith", traces.measuredWith(row)},
        });
        rows.append(item);
    }
    return rows;
}

// A difference that names the first row that differs, for the failure
// message.
QString firstDifference(const QJsonArray &a, const QJsonArray &b)
{
    if (a.size() != b.size()) {
        return QStringLiteral("%1 rows against %2").arg(a.size()).arg(b.size());
    }
    for (qsizetype i = 0; i < a.size(); ++i) {
        const auto x = a.at(i).toObject(), y = b.at(i).toObject();
        for (auto it = x.begin(); it != x.end(); ++it) {
            if (y.value(it.key()) != it.value()) {
                return QStringLiteral("row %1, %2: %3 against %4")
                    .arg(i)
                    .arg(it.key(), QString::fromUtf8(QJsonDocument(QJsonArray{it.value()}).toJson(QJsonDocument::Compact)).left(200),
                         QString::fromUtf8(QJsonDocument(QJsonArray{y.value(it.key())}).toJson(QJsonDocument::Compact)).left(200));
            }
        }
    }
    return {};
}

} // namespace

class TestUndo : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyCommandUndoesAndRedoes_data();
    void everyCommandUndoesAndRedoes();
    void undoneDeletionComesBackMeasuring();
    void undoLeavesOtherChangesAlone();
    void stepNames();
    void typingMergesUntilFocusMovesOrASecondPasses();
    void mergingBackToTheStartDropsTheStep();
    void replayRecordsNothing();
    void notUndoable();
    void historyEndsWithTheSession();
    void discardedStepsLetGo();

private:
    // Two measurements (mic 1 and 2, reference 0), a snapshot of the first
    // and the average of the two live ones, with the first selected, and
    // an empty history.
    void fixture();
    TracesViewModel &traces()
    {
        return *m_app->traces();
    }
    UndoViewModel &undo()
    {
        return *m_app->undo();
    }
    QString name(int row)
    {
        return traces().data(traces().index(row), TracesViewModel::NameRole).toString();
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    qint64 m_now = 0;
    std::unique_ptr<AppViewModel> m_app;
};

void TestUndo::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    AppViewModel::Options options;
    options.settingsPath = QDir(m_dir->path()).filePath(QStringLiteral("settings.ini"));
    options.dataFolder = QDir(m_dir->path()).filePath(QStringLiteral("data"));
    m_app = std::make_unique<AppViewModel>(options);
    m_app->context().audio().addPlugin(
        QSharedPointer<SimulatedPlugin>::create(std::vector<audio::SimulatedSignal::Mic>{}, 48000, 1, true));
    QVERIFY(m_app->inputs()->indexOf(DEVICE) >= 0);
    // A fixed clock: merging is tested by moving it.
    m_now = 0;
    undo().setClock([this]() {
        return m_now;
    });
}

void TestUndo::cleanup()
{
    m_app.reset();
    m_dir.reset();
}

void TestUndo::fixture()
{
    auto &t = traces();
    t.addMeasurement(config(1, 0));
    t.addMeasurement(config(2, 0));
    t.stopAll();
    t.storeSnapshot(0);
    t.select(0);
    t.select(1, TracesViewModel::Toggle);
    t.averageSelected();
    t.select(0);
    undo().clear();
    QCOMPARE(t.rowCount(), 4);   // Measurement 1, Measurement 2, Average 1 | snapshot
}

using Command = std::function<void(AppViewModel &)>;
Q_DECLARE_METATYPE(Command)

void TestUndo::everyCommandUndoesAndRedoes_data()
{
    QTest::addColumn<Command>("command");
    QTest::addColumn<QString>("step");

    auto live = [](AppViewModel &app) {
        app.traces()->select(0);
        return app.traces()->current()->measurement();
    };
    auto snapshot = [](AppViewModel &app) {
        app.traces()->select(app.traces()->rowCount() - 1);
        return app.traces()->current()->snapshot();
    };

    // the Traces panel (§5.6)
    QTest::newRow("rename") << Command([](AppViewModel &app) {
        app.traces()->rename(0, "Main L");
    }) << "Rename 'Measurement 1'";
    QTest::newRow("rename from the inspector") << Command([](AppViewModel &app) {
        app.traces()->current()->setName("Main L");
    }) << "Rename 'Measurement 1'";
    QTest::newRow("hide") << Command([](AppViewModel &app) {
        app.traces()->setVisible(3, false);
    }) << "Hide '{snapshot}'";
    QTest::newRow("hide selected") << Command([](AppViewModel &app) {
        app.traces()->select(0);
        app.traces()->select(1, TracesViewModel::Toggle);
        app.traces()->hideSelected();
    }) << "Hide 2 traces";
    QTest::newRow("show all") << Command([](AppViewModel &app) {
        app.traces()->setVisible(1, false);
        app.traces()->setVisible(2, false);
        app.undo()->clear();
        app.traces()->showAll();
    }) << "Show all traces";
    QTest::newRow("colour slot") << Command([](AppViewModel &app) {
        app.traces()->setSlot(0, 5);
    }) << "Change colour of 'Measurement 1'";
    QTest::newRow("custom colour") << Command([](AppViewModel &app) {
        app.traces()->setCustomColor(0, QColor("#123456"));
    }) << "Change colour of 'Measurement 1'";
    QTest::newRow("move") << Command([](AppViewModel &app) {
        QVERIFY(app.traces()->moveDown(0));
    }) << "Move 'Measurement 1'";
    QTest::newRow("duplicate") << Command([](AppViewModel &app) {
        QVERIFY(app.traces()->duplicate(0) >= 0);
    }) << "Duplicate 'Measurement 1'";
    QTest::newRow("delete with a dependent") << Command([](AppViewModel &app) {
        app.traces()->remove({0});
    }) << "Delete 2 traces";
    QTest::newRow("delete a snapshot") << Command([](AppViewModel &app) {
        app.traces()->remove({3});
    }) << "Delete '{snapshot}'";
    QTest::newRow("delete selected") << Command([](AppViewModel &app) {
        app.traces()->select(2);
        app.traces()->select(3, TracesViewModel::Toggle);
        app.traces()->removeSelected();
    }) << "Delete 2 traces";
    QTest::newRow("store snapshot") << Command([](AppViewModel &app) {
        QVERIFY(app.traces()->storeSnapshot(1) >= 0);
    }) << "Store snapshot of 'Measurement 2'";
    QTest::newRow("store all") << Command([](AppViewModel &app) {
        app.traces()->clearSelection();
        QCOMPARE(app.traces()->storeAllLive(), 2);
    }) << "Store 2 snapshots";
    QTest::newRow("average") << Command([](AppViewModel &app) {
        app.traces()->select(1);
        app.traces()->select(3, TracesViewModel::Toggle);
        QVERIFY(app.traces()->averageSelected() >= 0);
    }) << "Add 'Average 2'";
    QTest::newRow("new measurement") << Command([](AppViewModel &app) {
        QVERIFY(app.traces()->newMeasurement() >= 0);
    }) << "Add 'Measurement 3'";

    // the measurement inspector (§5.7)
    QTest::newRow("mic") << Command([live](AppViewModel &app) {
        live(app)->setMicChannel(0);
    }) << "Change mic input";
    QTest::newRow("reference: RTA only") << Command([live](AppViewModel &app) {
        auto *m = live(app);
        m->setReferenceIndex(static_cast<int>(m->referenceOptions().size()) - 1);
    }) << "Change reference";
    QTest::newRow("reference: internal") << Command([live](AppViewModel &app) {
        auto *m = live(app);
        m->setReferenceIndex(static_cast<int>(m->referenceOptions().size()) - 2);
    }) << "Change reference";
    QTest::newRow("resolution") << Command([live](AppViewModel &app) {
        live(app)->setResolution(MeasurementSettingsViewModel::Detailed);
    }) << "Change resolution";
    QTest::newRow("FFT size") << Command([live](AppViewModel &app) {
        live(app)->setFftSizeIndex(Meta::Measurement::LFT);
    }) << "Change resolution";
    QTest::newRow("averaging") << Command([live](AppViewModel &app) {
        live(app)->setAveraging(MeasurementSettingsViewModel::Short);
    }) << "Change averaging";
    QTest::newRow("averaging off") << Command([live](AppViewModel &app) {
        live(app)->setAveraging(MeasurementSettingsViewModel::AveragingOff);
    }) << "Change averaging";
    QTest::newRow("averaging type") << Command([live](AppViewModel &app) {
        live(app)->setAveragingType(Meta::Measurement::FIFO);
    }) << "Change averaging type";
    QTest::newRow("low-pass") << Command([live](AppViewModel &app) {
        live(app)->setLowPassIndex(static_cast<int>(Filter::Frequency::OneHz));
    }) << "Change averaging";
    QTest::newRow("FIFO depth") << Command([live](AppViewModel &app) {
        live(app)->setFifoDepth(32);
    }) << "Change averaging";
    QTest::newRow("window") << Command([live](AppViewModel &app) {
        live(app)->setWindow(WindowFunction::Rectangular);
    }) << "Change window";
    QTest::newRow("delay") << Command([live](AppViewModel &app) {
        live(app)->setDelaySamples(480);
    }) << "Change delay";
    QTest::newRow("polarity") << Command([live](AppViewModel &app) {
        live(app)->setPolarity(true);
    }) << "Change polarity";
    QTest::newRow("gain") << Command([live](AppViewModel &app) {
        live(app)->setGain(-6);
    }) << "Change gain";
    QTest::newRow("reference gain") << Command([live](AppViewModel &app) {
        live(app)->setOffset(94);
    }) << "Change reference gain";
    QTest::newRow("input filter") << Command([live](AppViewModel &app) {
        live(app)->setInputFilter(Meta::Measurement::A);
    }) << "Change input filter";
    QTest::newRow("load calibration") << Command([live](AppViewModel &app) {
        const QString cal = calibrationFile;
        QVERIFY(live(app)->loadCalibration(QUrl::fromLocalFile(cal)));
    }) << "Load calibration file";
    QTest::newRow("load another calibration") << Command([live](AppViewModel &app) {
        const QString cal = calibrationFile;
        auto *m = live(app);
        QVERIFY(m->loadCalibration(QUrl::fromLocalFile(cal)));
        QFile file(cal);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("20\t-1.0\t0\n1000\t0.5\t0\n20000\t2.0\t0\n");
        file.close();
        app.undo()->clear();
        QVERIFY(m->loadCalibration(QUrl::fromLocalFile(cal)));
    }) << "Load calibration file";
    QTest::newRow("stop using calibration") << Command([live](AppViewModel &app) {
        const QString cal = calibrationFile;
        auto *m = live(app);
        QVERIFY(m->loadCalibration(QUrl::fromLocalFile(cal)));
        app.undo()->clear();
        m->setUseCalibration(false);
    }) << "Stop using calibration";

    // the snapshot inspector (§5.7)
    QTest::newRow("notes") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setNotes("FOH, row 12");
    }) << "Change notes";
    QTest::newRow("snapshot gain") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setGain(3);
    }) << "Change gain";
    QTest::newRow("snapshot delay") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setDelayMs(1.5);
    }) << "Change delay";
    QTest::newRow("snapshot polarity") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setPolarity(true);
    }) << "Change polarity";
    QTest::newRow("flip magnitude") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setFlipMagnitude(true);
    }) << "Change flip magnitude";
    QTest::newRow("ignore coherence") << Command([snapshot](AppViewModel &app) {
        snapshot(app)->setIgnoreCoherence(true);
    }) << "Change ignore coherence";
}

// §14's test: each command, then undo gives the state before, redo the
// state after, twice over (a deleted trace comes back as itself each time).
void TestUndo::everyCommandUndoesAndRedoes()
{
    QFETCH(Command, command);
    QFETCH(QString, step);

    calibrationFile = QDir(m_dir->path()).filePath("mic.cal");
    {
        QFile file(calibrationFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("\"Sens Factor =-38.2dB\"\n20\t-3.5\t0\n1000\t0\t0\n20000\t4.25\t0\n");
    }
    fixture();
    // a snapshot's name has the time it was stored
    step.replace("{snapshot}", name(3));
    command(*m_app);
    const auto after = state(traces());
    QCOMPARE(undo().count(), 1);
    QCOMPARE(undo().text(0), step);
    QCOMPARE(m_app->commands()->text("edit.undo"), "Undo " + step);

    // The state before is the state after undoing: the command could have
    // changed the fixture before its step (the calibration rows do), so
    // take it there.
    undo().undo();
    const auto before = state(traces());
    QVERIFY2(before != after, "the command changed nothing");
    QCOMPARE(m_app->commands()->text("edit.redo"), "Redo " + step);
    for (int pass = 0; pass < 2; ++pass) {
        undo().redo();
        const auto redone = state(traces());
        QVERIFY2(redone == after, qPrintable(firstDifference(redone, after)));
        undo().undo();
        const auto undone = state(traces());
        QVERIFY2(undone == before, qPrintable(firstDifference(undone, before)));
    }
    QCOMPARE(undo().count(), 1);   // replaying recorded nothing
}

// A deleted live measurement comes back measuring if measuring is on, and
// its average reads it again.
void TestUndo::undoneDeletionComesBackMeasuring()
{
    fixture();
    auto &t = traces();
    t.startAll();
    const auto measurement = t.source(0);
    const auto average = t.source(2);
    QVERIFY(measurement->active());
    t.remove({0});
    QCOMPARE(t.rowCount(), 2);
    QVERIFY(!measurement->active());   // kept for undo, but not reading audio
    undo().undo();
    QCOMPARE(t.rowCount(), 4);
    QCOMPARE(t.source(0), measurement);   // the same objects, not copies
    QCOMPARE(t.source(2), average);
    QVERIFY(measurement->active());
    auto *computed = qobject_cast<Union *>(average.get());
    QVERIFY(computed);
    QCOMPARE(computed->getSource(0), measurement);
    // and they come back selected
    QCOMPARE(t.selectionCount(), 2);
    QCOMPARE(t.currentIndex(), 0);
    t.stopAll();
}

// A step puts back only what it changed: undoing a rename keeps the
// channels the Setup assistant set since, outside the history.
void TestUndo::undoLeavesOtherChangesAlone()
{
    fixture();
    auto &t = traces();
    t.rename(0, "Main L");
    t.measurement(0)->setDataChanel(0);
    t.measurement(0)->setGain(-3);
    undo().undo();
    QCOMPARE(name(0), QString("Measurement 1"));
    QCOMPARE(t.measurement(0)->dataChanel(), 0u);
    QCOMPARE(t.measurement(0)->gain(), -3.f);
}

// The Edit menu names the step (§14): "Undo Rename 'Main L'", "Redo
// Delete 2 traces".
void TestUndo::stepNames()
{
    fixture();
    auto &t = traces();
    auto &commands = *m_app->commands();
    QCOMPARE(commands.text("edit.undo"), QString("Undo"));
    QVERIFY(!commands.isEnabled("edit.undo"));
    QCOMPARE(commands.reason("edit.undo"), QString("Nothing to undo."));
    t.rename(0, "Main L");
    t.rename(0, "Main R");
    QCOMPARE(commands.text("edit.undo"), QString("Undo Rename 'Main L'"));
    QVERIFY(commands.isEnabled("edit.undo"));
    t.remove({1});   // and Average 1, which reads it
    QCOMPARE(commands.text("edit.undo"), QString("Undo Delete 2 traces"));
    QVERIFY(commands.trigger("edit.undo"));
    QCOMPARE(commands.text("edit.redo"), QString("Redo Delete 2 traces"));
    QVERIFY(commands.trigger("edit.undo"));
    QCOMPARE(name(0), QString("Main L"));
    QVERIFY(commands.trigger("edit.redo"));
    QCOMPARE(name(0), QString("Main R"));

    // the menu entry carries the same words
    const auto entries = commands.menuEntries(tr("Edit"));
    const auto entry = std::find_if(entries.cbegin(), entries.cend(), [](const QVariant &e) {
        return e.toMap().value("commandId").toString() == "edit.undo";
    });
    QVERIFY(entry != entries.cend());
    QCOMPARE(entry->toMap().value("text").toString(), QString("Undo Rename 'Main L'"));
    QVERIFY(entry->toMap().value("live").toBool());
}

// §14: typing in a field or dragging a slider is one step, merged until
// the control loses focus or 1 s passes. The second runs from the last
// change, so a long drag stays one step.
void TestUndo::typingMergesUntilFocusMovesOrASecondPasses()
{
    fixture();
    auto &t = traces();
    t.select(0);
    auto *m = t.current()->measurement();
    const float start = t.measurement(0)->gain();
    for (int step = 1; step <= 5; ++step) {
        m_now += 400;   // 2 s in all
        m->setGain(step);
    }
    QCOMPARE(undo().count(), 1);
    QCOMPARE(t.measurement(0)->gain(), 5.f);

    // focus moves on: the next change is a new step
    undo().endMerge();
    m_now += 100;
    m->setGain(6);
    QCOMPARE(undo().count(), 2);

    // more than a second later: a new step
    m_now += MergingStep::MERGE_MS + 1;
    m->setGain(7);
    QCOMPARE(undo().count(), 3);

    // another field, or another trace, does not merge
    m_now += 10;
    m->setOffset(3);
    QCOMPARE(undo().count(), 4);
    m_now += 10;
    t.select(1);
    t.current()->measurement()->setOffset(3);
    QCOMPARE(undo().count(), 5);

    undo().undo();
    undo().undo();
    undo().undo();
    QCOMPARE(t.measurement(0)->gain(), 6.f);
    undo().undo();
    QCOMPARE(t.measurement(0)->gain(), 5.f);
    undo().undo();
    QCOMPARE(t.measurement(0)->gain(), start);

    // choices (combo boxes, switches) never merge
    t.select(0);
    m_now += 10;
    m->setPolarity(true);
    m_now += 10;
    m->setPolarity(false);
    QCOMPARE(undo().count(), 2);
}

void TestUndo::mergingBackToTheStartDropsTheStep()
{
    fixture();
    auto *m = traces().current()->measurement();
    m->setDelaySamples(10);
    m_now += 100;
    m->setDelaySamples(0);
    QCOMPARE(undo().count(), 0);
    QVERIFY(!undo().canUndo());
}

void TestUndo::replayRecordsNothing()
{
    fixture();
    auto &t = traces();
    t.rename(0, "Main L");
    QVERIFY(t.moveDown(0));
    t.remove({3});
    QCOMPARE(undo().count(), 3);
    undo().undo();
    undo().undo();
    undo().undo();
    undo().redo();
    undo().redo();
    undo().redo();
    QCOMPARE(undo().count(), 3);
    QCOMPARE(undo().index(), 3);
}

// §14: starting and stopping, pausing, selection and view state are not
// steps.
void TestUndo::notUndoable()
{
    fixture();
    auto &t = traces();
    t.startAll();
    t.setPaused(0, true);
    t.setPaused(0, false);
    t.stopAll();
    t.select(1);
    t.selectAll();
    t.setShowHidden(true);
    t.resetAverages();
    m_app->layout()->setLayout(1);
    QCOMPARE(undo().count(), 0);
}

// §14: history ends on New session and Open.
void TestUndo::historyEndsWithTheSession()
{
    fixture();
    auto &t = traces();
    t.rename(0, "Main L");
    const QString file = QDir(m_dir->path()).filePath("a.osm2");
    QVERIFY(m_app->session()->saveAs(QUrl::fromLocalFile(file)));
    QVERIFY(undo().canUndo());
    QVERIFY(m_app->session()->open(QUrl::fromLocalFile(file)));
    QVERIFY(!undo().canUndo());
    QCOMPARE(name(0), QString("Main L"));

    t.rename(0, "Main R");
    QVERIFY(undo().canUndo());
    m_app->session()->newSession();
    QVERIFY(!undo().canUndo());
    QCOMPARE(undo().count(), 0);
    QCOMPARE(t.rowCount(), 0);
}

// A deleted trace lives in its step until history lets the step go: a new
// step after undo drops the redo branch, and clearing drops them all.
// (Under AddressSanitizer this also checks nothing is used after.)
void TestUndo::discardedStepsLetGo()
{
    fixture();
    auto &t = traces();
    // The removed row's chart goes at the next event loop pass.
    auto letGo = []() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    std::weak_ptr<Abstract::Source> gone = t.source(3);
    t.remove({3});
    letGo();
    QVERIFY(!gone.expired());   // the step holds it
    t.rename(0, "Main L");
    undo().clear();
    letGo();
    QVERIFY(gone.expired());

    std::weak_ptr<Abstract::Source> added;
    const int copy = t.duplicate(0);
    added = t.source(copy);
    undo().undo();              // taken out, held by the step
    letGo();
    QVERIFY(!added.expired());
    t.rename(0, "Main R");      // drops the redo branch
    letGo();
    QVERIFY(added.expired());
}

QTEST_MAIN(TestUndo)
#include "tst_undo.moc"
