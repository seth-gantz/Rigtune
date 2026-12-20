// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  engine::Context (ARCHITECTURE §4, T6, T22-T24): one engine owns its
 *  audio client, generator, source list and target trace, which OSM kept
 *  in singletons, and collects the engine's messages.
 *
 *  The Measurements created here use the machine's real audio client. With
 *  no input device they fail to open a stream and stay in error; nothing
 *  here depends on audio.
 *
 *  No numeric tolerances: the checks are about wiring.
 */
#include <memory>

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>

#include "threadutil.h"
#include "abstract/source.h"
#include "audio/client.h"
#include "context/context.h"
#include "generator/generator.h"
#include "generator/generatorthread.h"
#include "source/group.h"
#include "source/measurement.h"
#include "source/sourcelist.h"
#include "source/targettrace.h"

namespace {

class FakeSource : public Abstract::Source
{
public:
    FakeSource() : Abstract::Source(nullptr) {}
    Shared::Source clone() const override
    {
        return {};
    }
    void say(const QString &text)
    {
        emit message(QStringLiteral("Fake"), text);
    }
};

// Delivers the queued messages.
void settle()
{
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

} // namespace

class TestContext : public QObject
{
    Q_OBJECT

private slots:
    void contextsAreIndependent();
    void measurementsUseTheirContext();
    void sourceMessagesReachTheContext();
    void groupMessagesReachTheContextOnce();
    void removedSourcesAreNotForwarded();
    void generatorMessagesReachTheContext();
    void loadingCreatesMeasurementsInGroups();
};

// Two engines share nothing: no singletons are left.
void TestContext::contextsAreIndependent()
{
    engine::Context first, second;
    QVERIFY(&first.audio() != &second.audio());
    QVERIFY(&first.generator() != &second.generator());
    QVERIFY(&first.generator().thread() != &second.generator().thread());
    QVERIFY(first.sources() != second.sources());
    QVERIFY(&first.targetTrace() != &second.targetTrace());
    QCOMPARE(first.sharedGenerator().get(), &first.generator());

    // A new context starts with no sources; the app adds the first
    // measurement.
    QCOMPARE(first.sources()->count(), 0);
}

// The source list makes its Measurements through the context, and clones
// keep the original's context.
void TestContext::measurementsUseTheirContext()
{
    engine::Context context;
    auto added = context.sources()->addMeasurement();
    auto measurement = std::dynamic_pointer_cast<Measurement>(added);
    QVERIFY(measurement);
    QCOMPARE(context.sources()->count(), 1);
    QCOMPARE(measurement->deviceId(), context.audio().defaultDeviceId(audio::Plugin::Direction::Input));

    auto clone = std::dynamic_pointer_cast<Measurement>(measurement->clone());
    QVERIFY(clone);
    QVERIFY(clone.get() != measurement.get());

    auto direct = context.createMeasurement();
    QVERIFY(direct);
    QCOMPARE(context.sources()->count(), 1);    // not added to the list

    // A list without a factory cannot make Measurements.
    SourceList bare;
    QVERIFY(!bare.addMeasurement());
    QCOMPARE(bare.count(), 0);
}

void TestContext::sourceMessagesReachTheContext()
{
    engine::Context context;
    QSignalSpy spy(&context, &engine::Context::message);
    auto source = std::make_shared<FakeSource>();
    context.sources()->appendItem(Shared::Source(source), false);

    source->say(QStringLiteral("hello"));
    settle();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("Fake"));
    QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("hello"));
}

// A source inside a group is forwarded by the group's list, then by the
// group as a source of the top list: once.
void TestContext::groupMessagesReachTheContextOnce()
{
    engine::Context context;
    QSignalSpy spy(&context, &engine::Context::message);
    auto group = std::dynamic_pointer_cast<Source::Group>(context.sources()->addGroup());
    QVERIFY(group);
    auto source = std::make_shared<FakeSource>();
    group->add(Shared::Source(source));

    source->say(QStringLiteral("from a group"));
    settle();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("from a group"));
}

// A source taken out of the list, or moved into a group, is no longer
// forwarded by the list it left.
void TestContext::removedSourcesAreNotForwarded()
{
    engine::Context context;
    QSignalSpy spy(&context, &engine::Context::message);
    auto source = std::make_shared<FakeSource>();
    Shared::Source shared(source);
    context.sources()->appendItem(shared, false);
    context.sources()->removeItem(shared, false);

    source->say(QStringLiteral("gone"));
    settle();
    QCOMPARE(spy.count(), 0);

    context.sources()->appendItem(shared, false);
    auto group = std::dynamic_pointer_cast<Source::Group>(context.sources()->addGroup());
    QVERIFY(group);
    context.sources()->removeItem(shared, false);
    group->add(shared);
    source->say(QStringLiteral("moved"));
    settle();
    QCOMPARE(spy.count(), 1);
}

// GeneratorThread lives in its own thread; its messages arrive queued.
// runIn() is a blocking queued call that ThreadSanitizer can follow
// (tests/README.md, Sanitizers).
void TestContext::generatorMessagesReachTheContext()
{
    engine::Context context;
    QSignalSpy spy(&context, &engine::Context::message);
    GeneratorThread *thread = &context.generator().thread();
    osmtest::runIn(thread, [thread]() {
        emit thread->message(QStringLiteral("Generator"), QStringLiteral("test"));
    });
    QVERIFY(spy.wait(5000) || spy.count() == 1);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("Generator"));
}

// Loading a session makes Measurements with the top list's factory, also
// inside groups, whose own lists have none.
void TestContext::loadingCreatesMeasurementsInGroups()
{
    engine::Context context;
    QJsonObject measurement{{"type", "Measurement"}, {"data", QJsonObject{{"name", "Loaded"}}}};
    QJsonObject groupData{{"name", "Group"}, {"list", QJsonArray{measurement}}};
    QJsonArray list{measurement, QJsonObject{{"type", "Group"}, {"data", groupData}}};

    context.sources()->fromJSON(list, context.sources().get());
    QCOMPARE(context.sources()->count(), 2);
    QVERIFY(std::dynamic_pointer_cast<Measurement>(context.sources()->items().at(0)));
    auto group = std::dynamic_pointer_cast<Source::Group>(context.sources()->items().at(1));
    QVERIFY(group);
    QCOMPARE(group->sourceList()->count(), 1);
    auto nested = std::dynamic_pointer_cast<Measurement>(group->sourceList()->items().at(0));
    QVERIFY(nested);
    QCOMPARE(nested->name(), QStringLiteral("Loaded"));
}

QTEST_GUILESS_MAIN(TestContext)
#include "tst_context.moc"
