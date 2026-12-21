// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The audio additions of Phase 3 (ARCHITECTURE T25, PLAN §3.1) and
 *  engine::InputMonitor, on the simulated interface.
 *
 *  T25: a device lists its sample rates, a backend that can change the rate
 *  does so for streams opened afterwards, and a stream reports its buffer
 *  size. The simulated plugin offers 44.1, 48 and 96 kHz and writes blocks
 *  of 256 frames.
 *
 *  InputMonitor: per-channel Z-weighted Fast and Slow RMS, the peak of the
 *  last second and a clip latch, read in real time. These run the
 *  simulated interface's clock, so each takes a second or two.
 */
#include <cmath>
#include <limits>

#include <QSignalSpy>
#include <QtTest>

#include "testutil.h"
#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "audio/stream.h"
#include "context/context.h"
#include "generator/generator.h"
#include "monitor/inputmonitor.h"

using audio::SimulatedPlugin;
using audio::SimulatedSignal;
using engine::InputMonitor;

namespace {

const QString DEVICE = SimulatedPlugin::DEVICE_ID;

// A QIODevice that drops what it gets, for opening a stream by hand.
class NullDevice : public QIODevice
{
protected:
    qint64 writeData(const char *, qint64 size) override
    {
        return size;
    }
    qint64 readData(char *, qint64) override
    {
        return -1;
    }
};

// Waits until the monitor's Slow meter on `channel` has a full window
// (1 s) of samples taken after this call, plus margin for the blocks the
// simulated clock may deliver late.
void waitForSlowWindow()
{
    QTest::qWait(1300);
}

} // namespace

class TestInputMonitor : public QObject
{
    Q_OBJECT

private slots:
    void deviceListsItsRates();
    void rateAppliesToStreamsOpenedAfter();
    void closedMonitorReadsSilence();
    void levelsOfThePinkReference();
    void clipLatchesUntilReset();
    void loopbackIsSilentUntilTheGeneratorPlays();
};

// T25. The simulated device lists three rates; the client returns them,
// and refuses a rate the device does not list, leaving the format alone.
// A device the client does not know cannot be set.
void TestInputMonitor::deviceListsItsRates()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create());

    const QList<unsigned int> rates {44100, 48000, 96000};
    QCOMPARE(context.audio().sampleRates(DEVICE), rates);
    for (const auto &info : context.audio().getDeviceList()) {
        if (info.id() == DEVICE) {
            QCOMPARE(info.sampleRates(), rates);
        }
    }
    QVERIFY(context.audio().canSetSampleRate(DEVICE));
    QCOMPARE(context.audio().deviceInputFormat(DEVICE).sampleRate, 48000u);

    QVERIFY(!context.audio().setSampleRate(DEVICE, 22050));
    QCOMPARE(context.audio().deviceInputFormat(DEVICE).sampleRate, 48000u);

    QVERIFY(context.audio().setSampleRate(DEVICE, 44100));
    QCOMPARE(context.audio().deviceInputFormat(DEVICE).sampleRate, 44100u);

    QVERIFY(!context.audio().canSetSampleRate("no such device"));
    QVERIFY(!context.audio().setSampleRate("no such device", 48000));
}

// T25. A new rate leaves an open stream as it is and applies to the next
// one; each stream reports the backend's 256-frame blocks.
void TestInputMonitor::rateAppliesToStreamsOpenedAfter()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create());

    NullDevice sink;
    auto *stream = context.audio().openInput(DEVICE, &sink, context.audio().deviceInputFormat(DEVICE));
    QVERIFY(stream);
    QCOMPARE(stream->bufferSize(), SimulatedPlugin::BLOCK);
    QCOMPARE(stream->format().sampleRate, 48000u);

    auto &monitor = context.inputMonitor();
    QVERIFY(monitor.open(DEVICE));
    QCOMPARE(monitor.format().sampleRate, 48000u);

    QVERIFY(context.audio().setSampleRate(DEVICE, 96000));
    QCOMPARE(stream->format().sampleRate, 48000u);
    QCOMPARE(monitor.format().sampleRate, 48000u);

    QVERIFY(monitor.open(DEVICE));
    QCOMPARE(monitor.format().sampleRate, 96000u);
    QCOMPARE(monitor.format().channelCount, 5u);
    stream->close();
}

// Before open() and after close(), every channel reads as silence, there
// are no channels, and the format is invalid. open() and close() each
// announce the change once.
void TestInputMonitor::closedMonitorReadsSilence()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create());
    auto &monitor = context.inputMonitor();
    QSignalSpy openChanged(&monitor, &InputMonitor::openChanged);

    const auto silent = [](const InputMonitor::Level &level) {
        return std::isinf(level.fast) && level.fast < 0
               && std::isinf(level.slow) && level.slow < 0
               && std::isinf(level.peak) && level.peak < 0
               && !level.clipped;
    };
    QVERIFY(!monitor.isOpen());
    QVERIFY(monitor.levels().isEmpty());
    QVERIFY(silent(monitor.level(0)));
    QVERIFY(!monitor.format().isValid());

    QVERIFY(!monitor.open("no such device"));
    QVERIFY(!monitor.isOpen());
    QCOMPARE(openChanged.count(), 0);

    QVERIFY(monitor.open(DEVICE));
    QVERIFY(monitor.isOpen());
    QCOMPARE(monitor.deviceId(), DEVICE);
    QCOMPARE(openChanged.count(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(monitor.level(0).slow), 2000);
    QCOMPARE(monitor.levels().size(), 5);

    monitor.close();
    QVERIFY(!monitor.isOpen());
    QCOMPARE(openChanged.count(), 2);
    QVERIFY(monitor.levels().isEmpty());
    QVERIFY(silent(monitor.level(0)));
    QVERIFY(!monitor.format().isValid());
    monitor.close();
    QCOMPARE(openChanged.count(), 2);
}

// The reference channel carries the simulated pink noise at
// REFERENCE_RMS, -20 dBFS.
//
// Slow RMS: one second, 48000 samples, of a stationary Gaussian process.
// As in tst_simulated's referenceIsPinkAtItsLevel, the variance estimate
// has a relative variance of 2 * sum(rho^2) / N with sum(rho^2) = 96.0
// for this pink filter: 0.004 at N = 48000, so the RMS has a standard
// deviation of 0.27 dB. Tolerance 1.1 dB, 4 sigma. A wrong channel (a mic
// is 6 dB down, or filtered) or a wrong window would usually still pass
// this; the loopback test checks the level exactly with a sine.
//
// Peak: the largest sample of the last second. For 48000 samples of a
// near-Gaussian process the largest |x| is about 4.4 sigma, +12.9 dB over
// the RMS; it is below +6 dB (2 sigma) with probability about 10^-950 and
// above +20 dB (10 sigma) with about 10^-18 per sample. Bounds 6 and 20
// dB, so a peak that tracked the RMS, or that never decayed, fails.
//
// Fast RMS: 6000 samples, a standard deviation of 0.78 dB in power, and
// lumpy below that. Checked only to exist and to sit below the peak.
void TestInputMonitor::levelsOfThePinkReference()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create());
    auto &monitor = context.inputMonitor();
    QVERIFY(monitor.open(DEVICE));
    waitForSlowWindow();

    const auto level = monitor.level(0);
    const double expected = osmtest::db20(SimulatedSignal::REFERENCE_RMS);
    QVERIFY2(std::abs(level.slow - expected) <= 1.1,
             qPrintable(QString("Slow reads %1 dBFS, expected %2").arg(level.slow).arg(expected)));
    QVERIFY2(level.peak - level.slow >= 6 && level.peak - level.slow <= 20,
             qPrintable(QString("peak %1 dBFS over Slow %2").arg(level.peak).arg(level.slow)));
    QVERIFY(std::isfinite(level.fast));
    QVERIFY(level.fast <= level.peak);
    QVERIFY(!level.clipped);
    QCOMPARE(monitor.clipLevel(), InputMonitor::DEFAULT_CLIP_LEVEL);
}

// A sample at or above the clip level latches the channel's clip light
// until resetClip(). With the level at -30 dBFS, 10 dB under the
// reference's RMS, the pink noise crosses it within milliseconds; the
// latch must survive at least one Slow window, then clear on reset and
// latch again.
void TestInputMonitor::clipLatchesUntilReset()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create());
    auto &monitor = context.inputMonitor();
    monitor.setClipLevel(-30);
    QCOMPARE(monitor.clipLevel(), -30.0);
    QVERIFY(monitor.open(DEVICE));

    QTRY_VERIFY_WITH_TIMEOUT(monitor.level(0).clipped, 2000);
    monitor.setClipLevel(InputMonitor::DEFAULT_CLIP_LEVEL);
    waitForSlowWindow();
    QVERIFY(monitor.level(0).clipped);

    monitor.resetClip();
    QVERIFY(!monitor.level(0).clipped);
    waitForSlowWindow();
    QVERIFY(!monitor.level(0).clipped);

    monitor.setClipLevel(-30);
    QTRY_VERIFY_WITH_TIMEOUT(monitor.level(0).clipped, 2000);
}

// With the loopback, the reference input is the generator's first output
// (as when an interface's output is cabled back to an input). Silent
// before the generator plays; then a 1 kHz sine at -20 dB gain, amplitude
// 0.1; silent again within a Slow window after it stops.
//
// The sine at 48 kHz has exactly 48 samples per period, so the 1 s Slow
// window holds 1000 whole periods at any phase and its mean square is
// A^2 / 2 to rounding: -23.0103 dBFS. The peak is the largest sample, at
// most half a sample (pi/48 rad) from the crest: between
// 20·log10(0.1·cos(pi/48)) = -20.019 and -20 dBFS. The float samples and
// the meter's summation add about 1e-6 relative.
//
// A loopback resync (the simulated output and input run on separate
// threads; a stall over 10 ms makes the input jump) breaks the sine's
// phase. The mean square of a sine segment differs from A^2 / 2 by at
// most A^2 / 2 · 1 / (N sin w), w = 2 pi 1000 / 48000, so each break moves
// the 1 s mean square by at most 2 · 7.7 / 48000 = 3.2e-4 relative, 0.0014
// dB. The peak bounds hold across a break.
//
// Tolerance 0.01 dB on the RMS, seven breaks' worth in one second, and on
// each peak bound: a tenth of a 0.1 dB gain step, the finest the interface
// offers; a wrong window, a fade still running or a dropped block fails.
void TestInputMonitor::loopbackIsSilentUntilTheGeneratorPlays()
{
    engine::Context context;
    context.audio().addPlugin(QSharedPointer<SimulatedPlugin>::create(
                                  std::vector<SimulatedSignal::Mic> {}, 48000, 1, true));
    auto &monitor = context.inputMonitor();
    QVERIFY(monitor.open(DEVICE));
    waitForSlowWindow();
    const auto before = monitor.level(0);
    QVERIFY2(std::isinf(before.slow) && std::isinf(before.peak),
             qPrintable(QString("reference reads %1 dBFS before the generator plays").arg(before.slow)));
    QVERIFY(std::isfinite(monitor.level(1).slow));   // the mics' own noise

    auto &generator = context.generator();
    generator.setDeviceId(DEVICE);
    generator.setChannels(QSet<int> {0});
    generator.setType(2);   // Sin
    generator.setFrequency(1000);
    generator.setGain(-20);
    generator.setEnabled(true);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(monitor.level(0).peak), 2000);
    waitForSlowWindow();

    const auto playing = monitor.level(0);
    const double rms = 20 * std::log10(0.1 / std::sqrt(2.0));
    QVERIFY2(std::abs(playing.slow - rms) <= 0.01,
             qPrintable(QString("Slow reads %1 dBFS, expected %2").arg(playing.slow, 0, 'f', 4).arg(rms, 0, 'f', 4)));
    const double crest = 20 * std::log10(0.1 * std::cos(M_PI / 48));
    QVERIFY2(playing.peak >= crest - 0.01 && playing.peak <= -20 + 0.01,
             qPrintable(QString("peak reads %1 dBFS").arg(playing.peak, 0, 'f', 4)));
    QVERIFY(!playing.clipped);

    generator.setEnabled(false);
    waitForSlowWindow();
    const auto after = monitor.level(0);
    QVERIFY2(std::isinf(after.slow) && std::isinf(after.peak),
             qPrintable(QString("reference reads %1 dBFS after the generator stopped").arg(after.slow)));
}

QTEST_GUILESS_MAIN(TestInputMonitor)
#include "tst_inputmonitor.moc"
