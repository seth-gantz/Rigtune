// SPDX-License-Identifier: GPL-3.0-or-later
/*
 *  Opening and exporting OSM 1.5 `.osm` files (DESIGN.md §15, D67;
 *  ARCHITECTURE.md §6; PLAN.md §4.2), through the session view model as
 *  File ▸ Open and File ▸ Export run it, over tests/fixtures/osm-1.5.2: the
 *  files OSM 1.5.2 wrote.
 *
 *  "Exactly" is what OSM 1.5.2 gives back itself. A snapshot keeps its
 *  phase as a unit vector of floats and saves its angle, so each opening
 *  and saving turns a phase x into atan2f(sinf(x), cosf(x)), which can be
 *  another float, again on every cycle (U20). The test computes that with
 *  the engine's own Complex::polar() and arg(), once per cycle, and
 *  requires every snapshot phase to be exactly that, with no tolerance; on
 *  Linux the first cycle must also give exactly the values the fixtures'
 *  roundtrip.json recorded from OSM 1.5.2 (its README). Nothing else may
 *  change but two things, by design: a measurement opens stopped (§3), so
 *  its "active" reads false, and one whose interface is not connected
 *  takes the default (D67).
 */
#include <cmath>
#include <memory>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "math/complex.h"
#include "source/stored.h"
#include "testutil.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/bannerviewmodel.h"
#include "viewmodels/sessionviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/undoviewmodel.h"

using audio::SimulatedPlugin;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;

QString fixture(const QString &name)
{
    return QDir(QStringLiteral(OSM_FIXTURES_DIR)).filePath(name);
}

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

void writeBytes(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(bytes);
}

// `node` with the value at `path` replaced; a step that is a number is an
// index into an array: {"list", "3", "data", "count"}
QJsonValue replaced(const QJsonValue &node, QStringList path, const QJsonValue &value)
{
    if (path.isEmpty()) {
        return value;
    }
    const auto step = path.takeFirst();
    bool isIndex = false;
    const int index = step.toInt(&isIndex);
    if (isIndex) {
        auto array = node.toArray();
        array.replace(index, replaced(array.at(index), path, value));
        return array;
    }
    auto object = node.toObject();
    object[step] = replaced(object.value(step), path, value);
    return object;
}

QString text(const QJsonValue &value)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1).left(120);
}

// Every value that differs between two JSON trees, by the path the
// offline runner writes in roundtrip.json: ".list[7].data.ftdata[3][1]".
// A key or element on one side only is "structural".
struct Differences {
    QMap<QString, QPair<QJsonValue, QJsonValue>> changed;
    QStringList structural;

    void collect(const QJsonValue &a, const QJsonValue &b, const QString &path)
    {
        if (a.type() != b.type() && !(a.isDouble() && b.isDouble())) {
            structural << QStringLiteral("%1: %2 against %3").arg(path, text(a), text(b));
            return;
        }
        if (a.isObject()) {
            const auto x = a.toObject(), y = b.toObject();
            for (auto it = x.begin(); it != x.end(); ++it) {
                if (!y.contains(it.key())) {
                    structural << QStringLiteral("%1.%2 is gone").arg(path, it.key());
                } else {
                    collect(it.value(), y.value(it.key()), path + QLatin1Char('.') + it.key());
                }
            }
            for (auto it = y.begin(); it != y.end(); ++it) {
                if (!x.contains(it.key())) {
                    structural << QStringLiteral("%1.%2 is new").arg(path, it.key());
                }
            }
        } else if (a.isArray()) {
            const auto x = a.toArray(), y = b.toArray();
            if (x.size() != y.size()) {
                structural << QStringLiteral("%1: %2 elements against %3").arg(path).arg(x.size()).arg(y.size());
                return;
            }
            for (qsizetype i = 0; i < x.size(); ++i) {
                collect(x.at(i), y.at(i), QStringLiteral("%1[%2]").arg(path).arg(i));
            }
        } else if (a != b) {
            changed.insert(path, {a, b});
        }
    }
};

// What `cycles` openings and savings make of a snapshot's phase: the
// engine's own conversion (Stored::fromJSON, toJSON).
double phaseAfter(double phase, int cycles)
{
    auto value = static_cast<float>(phase);
    for (int i = 0; i < cycles; ++i) {
        Complex vector;
        vector.polar(value);
        value = vector.arg();
    }
    return value;
}

// Every snapshot phase in a file, by its path: ftdata rows, column 3.
void collectPhases(const QJsonValue &value, const QString &path, QMap<QString, double> &phases)
{
    if (value.isObject()) {
        const auto object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            const auto at = path + QLatin1Char('.') + it.key();
            if (it.key() == QLatin1String("ftdata")) {
                const auto rows = it.value().toArray();
                for (qsizetype i = 0; i < rows.size(); ++i) {
                    phases.insert(QStringLiteral("%1[%2][3]").arg(at).arg(i), rows.at(i).toArray().at(3).toDouble());
                }
            } else {
                collectPhases(it.value(), at, phases);
            }
        }
    } else if (value.isArray()) {
        const auto array = value.toArray();
        for (qsizetype i = 0; i < array.size(); ++i) {
            collectPhases(array.at(i), QStringLiteral("%1[%2]").arg(path).arg(i), phases);
        }
    }
}

} // namespace

class TestOsmFiles : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void opensEveryItemType();
    void exportGivesBackWhatOsmDoes_data();
    void exportGivesBackWhatOsmDoes();
    void ownFormatKeepsEveryType();
    void snapshotAndEqualizerFilesJoinTheSession();
    void saveNeverWritesTheOsmFile();
    void damagedFilesSayWhatIsWrong_data();
    void damagedFilesSayWhatIsWrong();
    void ownFormatIgnoresUnknownKeys();
    void snapshotPhaseSettles();

private:
    TracesViewModel &traces() { return *m_app->traces(); }
    SessionViewModel &session() { return *m_app->session(); }
    QString temp(const QString &name) const { return QDir(m_dir->path()).filePath(name); }
    // `exported` against the fixture `name`, both whole files, with the
    // expectations of the header comment
    // `cycles`: how many times the data was opened and saved
    void compareWithFixture(const QJsonObject &exported, const QString &name, int cycles = 1);

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppViewModel> m_app;
};

void TestOsmFiles::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    AppViewModel::Options options;
    options.settingsPath = temp(QStringLiteral("settings.ini"));
    options.dataFolder = temp(QStringLiteral("data"));
    m_app = std::make_unique<AppViewModel>(options);
    m_app->context().audio().addPlugin(
        QSharedPointer<SimulatedPlugin>::create(std::vector<audio::SimulatedSignal::Mic>{}, 48000, 1, true));
}

void TestOsmFiles::cleanup()
{
    m_app.reset();
    m_dir.reset();
}

void TestOsmFiles::compareWithFixture(const QJsonObject &exported, const QString &name, int cycles)
{
    const auto original = readJson(fixture(name));
    QVERIFY(!original.isEmpty());
    const auto changes = readJson(fixture(QStringLiteral("roundtrip.json"))).value("changed").toObject().value(name).toObject();

    Differences d;
    d.collect(original, exported, {});
    QVERIFY2(d.structural.isEmpty(), qPrintable(d.structural.mid(0, 8).join('\n')));

    QMap<QString, double> phases;
    collectPhases(original, {}, phases);
    int moving = 0;
    for (auto it = phases.begin(); it != phases.end(); ++it) {
        const double after = phaseAfter(it.value(), cycles);
        moving += after != static_cast<double>(static_cast<float>(it.value())) ? 1 : 0;
        it.value() = after;
    }

    int moved = 0;
    for (auto it = d.changed.cbegin(); it != d.changed.cend(); ++it) {
        const auto &path = it.key();
        const double was = it.value().first.toDouble(), now = it.value().second.toDouble();
        // a measurement opens stopped (§3)
        static const QRegularExpression active(QStringLiteral("^\\.list\\[(\\d+)\\]\\.data\\.active$"));
        const auto match = active.match(path);
        if (match.hasMatch() && it.value().first.toBool() && !it.value().second.toBool()) {
            const auto item = original.value("list").toArray().at(match.captured(1).toInt()).toObject();
            QVERIFY2(item.value("type") == "Measurement", qPrintable(path));
            continue;
        }
        // The fixtures were measured on the offline runner's "Offline
        // input", which this machine lacks: the measurement takes the
        // default interface, as in OSM, and §3's banner names the missing
        // one (D67).
        static const QRegularExpression device(QStringLiteral("^\\.list\\[(\\d+)\\]\\.data\\.deviceName$"));
        if (device.match(path).hasMatch() && it.value().first == "Offline input") {
            QVERIFY2(m_app->banners()->contains("device"), "the interface is missing, and no banner says so");
            continue;
        }
        QVERIFY2(phases.contains(path), qPrintable(QStringLiteral("%1 changed: %2 to %3").arg(path, text(it.value().first), text(it.value().second))));
        // exactly the engine's conversion (header comment)
        QVERIFY2(now == phases.value(path),
                 qPrintable(QStringLiteral("%1: %2 to %3, not %4").arg(path).arg(was, 0, 'g', 17).arg(now, 0, 'g', 17).arg(phases.value(path), 0, 'g', 17)));
#ifdef Q_OS_LINUX
        // ... which on Linux is what OSM 1.5.2 gave back
        if (cycles == 1) {
            QVERIFY2(changes.contains(path), qPrintable(path + " is not in roundtrip.json"));
            QCOMPARE(now, changes.value(path).toDouble());
        }
#endif
        ++moved;
    }
    QCOMPARE(moved, moving);   // and none that should have moved stayed
#ifdef Q_OS_LINUX
    if (cycles == 1) {
        QCOMPARE(moved, int(changes.size()));
    }
#else
    Q_UNUSED(changes)
#endif
}

// Every item type, the group's members in its place with its name before
// theirs, and the banner that names the format (D15).
void TestOsmFiles::opensEveryItemType()
{
    QVERIFY(session().open(QUrl::fromLocalFile(fixture("session.osm"))));
    auto &t = traces();
    QStringList rows;
    for (int row = 0; row < t.rowCount(); ++row) {
        const auto index = t.index(row);
        const auto group = t.data(index, TracesViewModel::GroupRole).toString();
        rows << (group.isEmpty() ? QString() : group + " / ") + t.data(index, TracesViewModel::NameRole).toString()
                    + " (" + t.kindLabel(row) + ")";
    }
    rows.sort();
    const QStringList expected{
        "Equalizer (equaliser)",
        "Fixture group / ELC (standard line)",
        "Fixture group / Measure @ 11:38 (snapshot)",
        "Fixture measurement (live)",
        "LR HPF 4 (filter)",
        "Measure @ 11:38 (snapshot)",
        "Measure @ 11:38 (snapshot)",
        "Weighting A (standard line)",
        "Windowing (windowing)",
        "dB Diff (difference)",
    };
    QCOMPARE(rows, expected);
    QVERIFY(!t.measuring());

    // the member's accessible name says where it is
    for (int row = 0; row < t.rowCount(); ++row) {
        if (t.data(t.index(row), TracesViewModel::NameRole) == "ELC") {
            QVERIFY(t.data(t.index(row), TracesViewModel::AccessibleRole).toString().startsWith("ELC, in group Fixture group, "));
        }
    }

    auto &banners = *m_app->banners();
    QVERIFY(banners.contains("device"));   // "Offline input is not connected." (§3)
    banners.dismiss();
    QCOMPARE(banners.id(), QString("osm"));
    QVERIFY(banners.text().startsWith("Opened an Open Sound Meter 1.5 file. Saving will use the "));
    QCOMPARE(session().title(), QString("session"));
    QVERIFY(session().fileUrl().isEmpty());
    QCOMPARE(QFileInfo(session().suggestedFile().toLocalFile()).fileName(), QString("session.appsession"));
    QVERIFY(!session().modified());
    QVERIFY(!m_app->undo()->canUndo());

    // a session of this app's own takes the banner away
    QVERIFY(session().saveAs(QUrl::fromLocalFile(temp("own"))));
    QVERIFY(session().open(QUrl::fromLocalFile(temp("own.appsession"))));
    QVERIFY(banners.id() != QString("osm"));
}

// Open, then File ▸ Export ▸ Session as OSM 1.5 file: every key of every
// item type comes back, groups and equaliser filters included, and every
// data array is what OSM 1.5.2 gives back.
void TestOsmFiles::exportGivesBackWhatOsmDoes_data()
{
    QTest::addColumn<QString>("name");
    QTest::newRow("session") << "session.osm";
    QTest::newRow("one snapshot") << "stored.osm";
    QTest::newRow("one equaliser") << "equalizer.osm";
}

void TestOsmFiles::exportGivesBackWhatOsmDoes()
{
    QFETCH(QString, name);
    QVERIFY(session().open(QUrl::fromLocalFile(fixture(name))));
    QVERIFY(session().exportOsm(QUrl::fromLocalFile(temp("export"))));
    auto exported = readJson(temp("export.osm"));
    QCOMPARE(exported.value("type").toString(), QString("sourcelsist"));
    if (name == "session.osm") {
        compareWithFixture(exported, name);
        return;
    }
    // A one-item file joins the session as its item; the file's shape is
    // {"type": "stored" or "Equalizer", "data": ...}.
    const auto items = exported.value("list").toArray();
    QCOMPARE(items.size(), 1);
    const auto item = items.first().toObject();
    QCOMPARE(item.value("type").toString(), name == "stored.osm" ? QString("Stored") : QString("Equalizer"));
    const auto original = readJson(fixture(name));
    compareWithFixture(QJsonObject{{"type", original.value("type")}, {"data", item.value("data")}}, name);
}

// The app's own format holds the OSM session as it is: through Save and
// Open again, then Export, still every key and the same values.
void TestOsmFiles::ownFormatKeepsEveryType()
{
    QVERIFY(session().open(QUrl::fromLocalFile(fixture("session.osm"))));
    QVERIFY(session().saveAs(QUrl::fromLocalFile(temp("own"))));
    session().newSession();
    QCOMPARE(traces().rowCount(), 0);
    QVERIFY(session().open(QUrl::fromLocalFile(temp("own.appsession"))));
    QCOMPARE(traces().rowCount(), 10);
    QCOMPARE(traces().groups().size(), 1);
    QVERIFY(session().exportOsm(QUrl::fromLocalFile(temp("again.osm"))));
    compareWithFixture(readJson(temp("again.osm")), "session.osm", 2);
}

// D67: a one-snapshot or equaliser file adds its trace, as in OSM, and
// the step can be undone; a UUID the session has already is replaced.
void TestOsmFiles::snapshotAndEqualizerFilesJoinTheSession()
{
    QVERIFY(session().open(QUrl::fromLocalFile(fixture("session.osm"))));
    auto &t = traces();
    QCOMPARE(t.rowCount(), 10);
    const QUuid member = QUuid::fromString(readJson(fixture("stored.osm")).value("data").toObject().value("uuid").toString());
    QVERIFY(t.rowOf(member) >= 0);   // the group's snapshot is this file's

    QVERIFY(session().open(QUrl::fromLocalFile(fixture("stored.osm"))));
    QCOMPARE(t.rowCount(), 11);
    const int added = t.currentIndex();
    QVERIFY(added >= 0);
    QCOMPARE(t.kind(added), TracesViewModel::Snapshot);
    QVERIFY(t.uuidAt(added) != member);
    QVERIFY(t.data(t.index(added), TracesViewModel::GroupRole).toString().isEmpty());
    QCOMPARE(m_app->undo()->undoText(), QString("Undo Add 'Measure @ 11:38'"));
    QCOMPARE(session().title(), QString("session"));   // still the session it joined
    QVERIFY(session().modified());

    QVERIFY(session().open(QUrl::fromLocalFile(fixture("equalizer.osm"))));
    QCOMPARE(t.rowCount(), 12);
    QCOMPARE(t.kindLabel(t.currentIndex()), QString("equaliser"));
    m_app->undo()->undo();
    m_app->undo()->undo();
    QCOMPARE(t.rowCount(), 10);
}

// §15: Save writes this app's format; after an .osm file it asks where,
// and a name ending in .osm gets this app's extension instead.
void TestOsmFiles::saveNeverWritesTheOsmFile()
{
    const auto copy = temp("show.osm");
    QVERIFY(QFile::copy(fixture("session.osm"), copy));
    const auto before = readJson(copy);
    QVERIFY(session().open(QUrl::fromLocalFile(copy)));
    QVERIFY(!session().save());   // asks for a file
    QVERIFY(session().saveAs(QUrl::fromLocalFile(copy)));
    QCOMPARE(session().fileUrl(), QUrl::fromLocalFile(temp("show.appsession")));
    QCOMPARE(readJson(copy), before);
}

// PLAN.md §4.2: a damaged file gives a plain-language error, the open
// session stays, and nothing crashes (this test also runs under ASan).
void TestOsmFiles::damagedFilesSayWhatIsWrong_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("message");
    QTest::addColumn<QString>("logged");   // empty: nothing
    const QString damaged = "%1 isn't a session file, or it is damaged.";

    QFile file(fixture("session.osm"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto whole = file.readAll();
    QTest::newRow("empty") << QByteArray() << damaged << QString();
    QTest::newRow("not JSON") << QByteArray("Measurement 1\t0 dB\n") << damaged << QString();
    for (const qsizetype size : {qsizetype(1), qsizetype(40), qsizetype(4000), whole.size() / 2, whole.size() - 1}) {
        QTest::newRow(qPrintable(QStringLiteral("cut at %1 bytes").arg(size))) << whole.left(size) << damaged << QString();
    }
    QTest::newRow("an array") << QByteArray("[1, 2]") << damaged << QString();
    QTest::newRow("another type") << QByteArray(R"({"type": "measurement", "data": {}})") << damaged << QString();
    QTest::newRow("list not an array") << QByteArray(R"({"type": "sourcelsist", "list": {}})") << damaged << QString();
    QTest::newRow("snapshot without data") << QByteArray(R"({"type": "stored"})") << damaged << QString();
    QTest::newRow("snapshot with empty data") << QByteArray(R"({"type": "stored", "data": {}})") << damaged << QString();
    QTest::newRow("own format without engine") << QByteArray(R"({"format": ")" APP_ID R"(.session", "version": 1})") << damaged
                                               << QString();
    QTest::newRow("own format, newer") << QByteArray(R"({"format": ")" APP_ID
                                                     R"(.session", "version": 99, "engine": {"type": "sourcelsist", "list": []}})")
                                       << "%1 was saved by a newer version. Update the app to open it." << QString();

    // Values the engine loads without checking, each found by fuzzing the
    // fixtures under ASan and UBSan, where it crashed, ran out of memory or
    // read past an array (D67). The fixture is whole but for that one value;
    // the log names it, so each row shows which check refused the file.
    // session.osm: 0 Measurement, 1 and 2 Stored, 3 Union, 4 Filter,
    // 5 Windowing, 6 StandardLine, 7 Group (1: StandardLine), 8 Equalizer
    struct Edit {
        const char *row;
        const char *file;
        const char *path;
        QJsonValue value;
        const char *logged;
    };
    const Edit edits[] = {
        {"enum out of range", "session.osm", "list/0/data/averageType", 99, ".list[0].averageType is not a value of AverageType"},
        {"enum not whole", "session.osm", "list/4/data/type", 1.5, ".list[4].type is not a value of Type"},
        {"enum in a group", "session.osm", "list/7/data/list/1/data/mode", -1, ".list[7].list[1].mode is not a value of Mode"},
        {"delay out of range", "session.osm", "list/0/data/delay", 1e9, ".list[0].delay is out of range"},
        {"sample rate -1", "session.osm", "list/0/data/sampleRate", -1, ".list[0].sampleRate is out of range"},
        {"sample rate 2^31-1", "session.osm", "list/6/data/sampleRate", 2147483647, ".list[6].sampleRate is out of range"},
        {"calibration row of two", "session.osm", "list/0/data/calibration/list", QJsonArray{QJsonArray{1000, 0}},
         ".list[0].calibration has a short row"},
        {"calibration row a number", "session.osm", "list/0/data/calibration/list", QJsonArray{7}, ".list[0].calibration has a short row"},
        {"impulse row empty", "session.osm", "list/1/data/impulse/0", QJsonArray{}, ".list[1].impulse has a short row"},
        {"Union count -1", "session.osm", "list/3/data/count", -1, ".list[3].count is out of range"},
        {"Union count 11", "session.osm", "list/3/data/count", 11, ".list[3].count is out of range"},
        {"Filter order -1", "session.osm", "list/4/data/order", -1, ".list[4].order is out of range"},
        {"snapshot impulse row a number", "stored.osm", "data/impulse/3", 7, ".data.impulse has a short row"},
        {"equaliser filter sample rate", "equalizer.osm", "data/list/0/data/sampleRate", 1e9, ".data.list[0].sampleRate is out of range"},
        {"equaliser filter order 0", "equalizer.osm", "data/list/1/data/order", 0, ".data.list[1].order is out of range"},
    };
    for (const auto &edit : edits) {
        const auto root = replaced(readJson(fixture(edit.file)), QString(edit.path).split('/'), edit.value).toObject();
        QTest::newRow(edit.row) << QJsonDocument(root).toJson() << damaged << QStringLiteral("damaged.osm: %1").arg(edit.logged);
    }
    // the own format's session is checked the same way
    const auto engine = replaced(readJson(fixture("session.osm")), {"list", "3", "data", "operation"}, 99).toObject();
    const QJsonObject own{{"format", APP_ID ".session"}, {"version", 1}, {"engine", engine}};
    QTest::newRow("own format, enum out of range") << QJsonDocument(own).toJson() << damaged
                                                   << "damaged.osm: .list[3].operation is not a value of Operation";
}

void TestOsmFiles::damagedFilesSayWhatIsWrong()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QString, message);
    QFETCH(QString, logged);
    if (!logged.isEmpty()) {
        QTest::ignoreMessage(QtWarningMsg, qPrintable(logged));
    }
    MeasurementConfig config;
    config.deviceId = DEVICE;
    traces().addMeasurement(config);
    QCOMPARE(traces().rowCount(), 1);

    const auto path = temp("damaged.osm");
    writeBytes(path, bytes);
    QSignalSpy errors(&session(), &SessionViewModel::error);
    QVERIFY(!session().open(QUrl::fromLocalFile(path)));
    QCOMPARE(errors.size(), 1);
    QCOMPARE(errors.first().first().toString(), message.arg("damaged.osm"));
    QCOMPARE(traces().rowCount(), 1);   // the open session stays
}

// ARCHITECTURE.md §6: readers ignore keys they don't know, at every level.
void TestOsmFiles::ownFormatIgnoresUnknownKeys()
{
    QVERIFY(session().open(QUrl::fromLocalFile(fixture("session.osm"))));
    QVERIFY(session().saveAs(QUrl::fromLocalFile(temp("own"))));
    auto root = readJson(temp("own.appsession"));
    root["later"] = QJsonObject{{"anything", 1}};
    auto app = root["app"].toObject();
    app["panels"] = QJsonArray{1, 2, 3};
    root["app"] = app;
    auto engine = root["engine"].toObject();
    engine["comment"] = "not OSM's";
    auto list = engine["list"].toArray();
    for (qsizetype i = 0; i < list.size(); ++i) {
        auto item = list[i].toObject();
        auto data = item["data"].toObject();
        data["unknownKey"] = 42;
        item["data"] = data;
        item["extra"] = true;
        list[i] = item;
    }
    engine["list"] = list;
    root["engine"] = engine;
    writeBytes(temp("later.appsession"), QJsonDocument(root).toJson());

    session().newSession();
    QVERIFY(session().open(QUrl::fromLocalFile(temp("later.appsession"))));
    QCOMPARE(traces().rowCount(), 10);
    QVERIFY(session().exportOsm(QUrl::fromLocalFile(temp("later.osm"))));
    // A group keeps its own keys as the file had them, unknown ones too.
    auto exported = readJson(temp("later.osm"));
    auto items = exported["list"].toArray();
    for (qsizetype i = 0; i < items.size(); ++i) {
        auto item = items[i].toObject();
        auto data = item["data"].toObject();
        if (item["type"] == "Group" && data.contains("unknownKey")) {
            data.remove("unknownKey");
            item["data"] = data;
            items[i] = item;
        }
    }
    exported["list"] = items;
    compareWithFixture(exported, "session.osm", 2);
}

// U20 (tests/README.md): a snapshot opened and saved a second time should
// give back what the first save wrote. Each opening rebuilds the phase as
// a unit vector of floats and each save takes atan2f of it again, which
// moves some values by an ulp or two every time, without settling. A
// sweep of 100 000 angles across ±π, so that the result doesn't hang on
// one maths library's rounding: with glibc, 3 071 of them move again on
// the second cycle, 3 of those by two ulps.
void TestOsmFiles::snapshotPhaseSettles()
{
    constexpr int N = 100000;
    QJsonArray ftdata;
    for (int i = 0; i < N; ++i) {
        const float phase = -3.14159f + 6.28318f * static_cast<float>(i) / N;
        ftdata.append(QJsonArray{20.0 + i, 1.0, 0.0, static_cast<double>(phase), 1.0, 1.0, 1.0});
    }
    auto cycle = [](const QJsonObject &data) {
        Stored stored;
        stored.fromJSON(data);
        return stored.toJSON();
    };
    const auto first = cycle(QJsonObject{{"name", "U20"}, {"ftdata", ftdata}, {"impulse", QJsonArray{}}});
    const auto second = cycle(first);
    const auto a = first.value("ftdata").toArray(), b = second.value("ftdata").toArray();
    QCOMPARE(b.size(), a.size());
    int moved = 0;
    for (qsizetype i = 0; i < a.size(); ++i) {
        const double was = a.at(i).toArray().at(3).toDouble(), now = b.at(i).toArray().at(3).toDouble();
        moved += was != now ? 1 : 0;
    }
    qInfo("U20: %d of %d phases moved again on the second cycle", moved, N);
    OSM_EXPECT_FAIL_UNTRACKED("", "U20");
    QCOMPARE(moved, 0);
}

QTEST_MAIN(TestOsmFiles)
#include "tst_osmfiles.moc"
