/**
 *  Threading of the signal generator, for ThreadSanitizer (the CI TSan job
 *  runs this; under a normal build it is a plain functional test).
 *
 *  The app uses three threads around GeneratorThread:
 *    - GUI thread: Generator (the QML facade) queues every setter into the
 *      generator thread with QMetaObject::invokeMethod(..., Queued) and reads
 *      the getters (gain(), frequency(), channels(), ...) directly;
 *    - generator thread: GeneratorThread lives in itself (moveToThread in
 *      its constructor); setters run there and re-emit to the OutputDevice
 *      generators, which are its children;
 *    - audio thread: the output plugin (ALSA: a TimeCriticalPriority QThread;
 *      CoreAudio/WASAPI callbacks) calls QIODevice::read() on the active
 *      generator, i.e. OutputDevice::readData() -> sample(), which also reads
 *      GeneratorThread::channels() and evenPolarity().
 *
 *  generatorSettingsWhileAudioPulls reproduces exactly these roles without
 *  an audio device: the test's own generators are created in the generator
 *  thread, a std::thread plays the audio callback, and the test thread plays
 *  the GUI. The only functional assertions are that every sample is finite
 *  and within full scale and that nothing deadlocks; data races are TSan's
 *  job. outputDeviceWhileChangingSettings does the same through a real
 *  output device and is skipped when the machine has none.
 *
 *  Setters are queued with osmtest::post()/runIn() (common/threadutil.h)
 *  rather than invokeMethod("setX", Q_ARG(...)): same thread and ordering,
 *  but the hand-off is visible to TSan, so what it reports are races in the
 *  generator code, not in Qt's uninstrumented event queue.
 */
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>

#include <QtTest>

#include "testutil.h"
#include "threadutil.h"
#include "audio/client.h"
#include "generator/generatorthread.h"
#include "generator/pinknoise.h"
#include "generator/whitenoise.h"
#include "generator/sinnoise.h"
#include "generator/sinsweep.h"

class TestThreads : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void generatorSettingsWhileAudioPulls();
    void outputDeviceWhileChangingSettings();

private:
    //! Queue a burst of setter calls as Generator does, and read the
    //! getters from this (GUI) thread.
    void hammerSettings(int iteration);

    // v2: the thread takes the audio client it plays through (declared
    // first, so it outlives the thread).
    std::unique_ptr<audio::Client> m_client;
    std::unique_ptr<GeneratorThread> m_thread;
};

void TestThreads::initTestCase()
{
    m_client = std::make_unique<audio::Client>();
    m_thread = std::make_unique<GeneratorThread>(*m_client, nullptr);
    QVERIFY(m_thread->isRunning());
    QVERIFY(m_thread->thread() == m_thread.get());     // lives in itself
    GeneratorThread *thread = m_thread.get();
    osmtest::runIn(thread, [thread]() { thread->init(); });
    QCOMPARE(m_thread->getAvailableTypes().toStringList().size(), 9);
}

void TestThreads::cleanupTestCase()
{
    GeneratorThread *thread = m_thread.get();
    osmtest::runIn(thread, [thread]() { thread->setEnabled(false); });
    m_thread->quit();
    QVERIFY(m_thread->wait(5000));
    m_thread.reset();
}

void TestThreads::hammerSettings(int k)
{
    auto *t = m_thread.get();
    using osmtest::post;
    post(t, [t, k]() { t->setGain(-float(k % 40)); });
    post(t, [t, k]() { t->setFrequency(100 + (k % 900)); });
    post(t, [t, k]() { t->setStartFrequency(20 + (k % 50)); });
    post(t, [t, k]() { t->setEndFrequency(10000 + (k % 10000)); });
    post(t, [t, k]() { t->setDuration(0.5f + float(k % 4)); });
    post(t, [t, k]() { t->setEvenPolarity(k % 2 == 0); });
    post(t, [t, k]() { t->setChannels(k % 3 ? QSet<int> {0, 1} : QSet<int> {0}); });
    // Generator's getters read GeneratorThread directly from the GUI thread.
    volatile float gain = t->gain();
    volatile int f = t->frequency() + t->startFrequency() + t->endFrequency() + t->type();
    volatile bool b = t->evenPolarity() || t->enabled();
    volatile int channels = t->channels().size();
    volatile float duration = t->duration();
    Q_UNUSED(gain); Q_UNUSED(f); Q_UNUSED(b); Q_UNUSED(channels); Q_UNUSED(duration);
}

void TestThreads::generatorSettingsWhileAudioPulls()
{
    GeneratorThread *thread = m_thread.get();
    std::vector<OutputDevice *> devices;
    osmtest::runIn(thread, [&]() {
        devices = {new PinkNoise(thread), new WhiteNoise(thread), new SinNoise(thread), new SinSweep(thread)};
        for (auto *d : devices) {
            d->setSamplerate(48000);
            d->setChanelCount(2);
            d->open(QIODevice::ReadOnly);
        }
    });

    std::atomic<bool> stop{false};
    std::atomic<qint64> samples{0}, bad{0};
    std::thread audio([&]() {
        float buffer[2 * 256];
        while (!stop.load()) {
            for (auto *d : devices) {
                const qint64 got = d->read(reinterpret_cast<char *>(buffer), sizeof(buffer));
                for (qint64 i = 0; i < got / qint64(sizeof(float)); ++i) {
                    if (!std::isfinite(buffer[i]) || std::abs(buffer[i]) > 1.f) {
                        ++bad;
                    }
                }
                samples += got / qint64(sizeof(float));
            }
        }
    });

    QElapsedTimer timer;
    timer.start();
    int k = 0;
    while (timer.elapsed() < 500) {
        hammerSettings(k++);
        if (k % 50 == 0) {
            osmtest::runIn(thread, []() {});      // keep the generator thread's queue bounded
        }
    }
    osmtest::runIn(thread, []() {});
    stop = true;
    audio.join();

    osmtest::runIn(thread, [&]() {
        for (auto *d : devices) {
            d->close();
            delete d;
        }
    });
    qInfo("%d setting bursts, %lld samples pulled", k, static_cast<long long>(samples.load()));
    QVERIFY(samples.load() > 0);
    QCOMPARE(bad.load(), qint64(0));
}

void TestThreads::outputDeviceWhileChangingSettings()
{
    audio::Client *client = m_client.get();
    const auto id = client->defaultDeviceId(audio::Plugin::Direction::Output);
    if (id.isEmpty() || !client->isDevicePresent(id)) {
        QSKIP("no audio output device on this machine (on Linux CI, `modprobe snd-dummy` provides one)");
    }
    GeneratorThread *thread = m_thread.get();
    std::atomic<int> errors{0};
    auto connection = connect(thread, &GeneratorThread::deviceError, this, [&errors]() {
        ++errors;
    }, Qt::DirectConnection);
    osmtest::runIn(thread, [thread, id]() {
        thread->setDeviceId(id);
        thread->setChannels({0, 1});
        thread->setEnabled(true);
    });

    QElapsedTimer timer;
    timer.start();
    int k = 0;
    while (timer.elapsed() < 1000) {
        hammerSettings(k);
        if (k % 100 == 0) {
            // switch between pink, white, sine and sweep while playing
            osmtest::runIn(thread, [thread, k]() { thread->setType((k / 100) % 4); });
        }
        ++k;
        if (k % 50 == 0) {
            osmtest::runIn(thread, []() {});
        }
    }
    osmtest::runIn(thread, [thread]() { thread->setEnabled(false); });
    disconnect(connection);
    qInfo("device %s, %d setting bursts, %d device errors", qPrintable(client->deviceName(id)), k, errors.load());
    QCOMPARE(errors.load(), 0);
}

QTEST_GUILESS_MAIN(TestThreads)
#include "tst_threads.moc"
