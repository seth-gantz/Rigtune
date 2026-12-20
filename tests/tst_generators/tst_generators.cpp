/**
 *  Signal generators (src/generator/): PinkNoise, WhiteNoise, SinNoise,
 *  SinSweep. Samples are pulled with OutputDevice::sample(), as the output
 *  stream does, without an audio device.
 *
 *  The generators are owned by a real GeneratorThread (SinSweep requires one;
 *  the others connect to its gainChanged/frequencyChanged signals). The
 *  thread object is moved back to the test thread so that the generators can
 *  be its children and its signals reach them directly.
 *
 *  Noise spectra: Welch average (Hann, N = 4096, no overlap, 1024 segments =
 *  2^22 samples at 48 kHz), compared per octave band with the expected PSD
 *  in tests/reference/generators.json (see generate.py for the derivation).
 *  Each band allows 4.5 standard deviations of its own estimate (two-sided
 *  false-alarm probability < 1e-5 per band); the noise sequences are
 *  deterministic, so a pass is reproducible.
 */
#include <cmath>
#include <memory>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "threadutil.h"
#include "audio/client.h"
#include "generator/generatorthread.h"
#include "generator/pinknoise.h"
#include "generator/whitenoise.h"
#include "generator/sinnoise.h"
#include "generator/sinsweep.h"

namespace {

constexpr int kFs = 48000;
constexpr double kEpsF = 5.9604644775390625e-8;     // 2^-24

std::vector<float> pull(OutputDevice &device, size_t count, size_t skip = 0)
{
    for (size_t i = 0; i < skip; ++i) {
        device.sample();
    }
    std::vector<float> x(count);
    for (auto &v : x) {
        v = device.sample().f;
    }
    return x;
}

struct BandResult {
    QStringList failures;
    std::vector<double> centres, levelsDb;
};

BandResult checkBands(const std::vector<double> &psd, const QJsonArray &bands)
{
    BandResult r;
    for (const auto &value : bands) {
        const auto band = value.toObject();
        const int k0 = band["firstBin"].toInt(), k1 = band["lastBin"].toInt();
        double mean = 0;
        for (int k = k0; k <= k1; ++k) {
            mean += psd[static_cast<size_t>(k)];
        }
        mean /= (k1 - k0 + 1);
        const double expect = band["psd"].toDouble();
        const double deltaDb = osmtest::db10(mean / expect);
        const double tol = band["toleranceDb"].toDouble();
        qInfo("  %7.2f Hz band: %+.3f dB from expected (tolerance %.3f dB)",
              band["centre"].toDouble(), deltaDb, tol);
        if (std::abs(deltaDb) > tol) {
            r.failures << QString("%1 Hz: %2 dB").arg(band["centre"].toDouble()).arg(deltaDb, 0, 'f', 3);
        }
        r.centres.push_back(band["centre"].toDouble());
        r.levelsDb.push_back(osmtest::db10(mean));
    }
    return r;
}

double meanSquare(const std::vector<float> &x)
{
    double s = 0;
    for (float v : x) {
        s += double(v) * v;
    }
    return s / static_cast<double>(x.size());
}

double peakAbs(const std::vector<float> &x)
{
    double p = 0;
    for (float v : x) {
        p = std::max(p, std::abs(double(v)));
    }
    return p;
}

} // namespace

class TestGenerators : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void whiteIsFlat();
    void pinkFallsThreeDbPerOctave();
    void gainFollowsGenerator();
    void sineTone();
    void sineFollowsGeneratorFrequency();
    void sweepMatchesExponentialSweep();
    void sweepRestartsAfterDuration();
    void sweepFollowsGeneratorSettings();

private:
    // v2: the thread takes the audio client it plays through (declared
    // first, so it outlives the thread).
    std::unique_ptr<audio::Client> m_client;
    std::unique_ptr<GeneratorThread> m_thread;
};

void TestGenerators::initTestCase()
{
    m_client = std::make_unique<audio::Client>();
    m_thread = std::make_unique<GeneratorThread>(*m_client, nullptr);
    // GeneratorThread moves itself into its own thread; bring the object
    // back so generators can be created as its children here.
    QThread *here = QThread::currentThread();
    GeneratorThread *thread = m_thread.get();
    osmtest::runIn(thread, [thread, here]() { thread->moveToThread(here); });
    QCOMPARE(m_thread->thread(), here);
}

void TestGenerators::cleanupTestCase()
{
    m_thread->quit();
    QVERIFY(m_thread->wait(5000));
    m_thread.reset();
}

// Uniform on [-1, 1): flat PSD 2 / (3 fs) and mean square 1/3.
void TestGenerators::whiteIsFlat()
{
    OSM_LOAD_REFERENCE(ref, "generators.json");
    WhiteNoise white(m_thread.get());
    white.setSamplerate(kFs);
    const auto x = pull(white, static_cast<size_t>(ref["samples"].toDouble()));

    QVERIFY2(peakAbs(x) <= 1.0, qPrintable(QString::number(peakAbs(x))));
    const auto w = ref["white"].toObject();
    const double msDb = osmtest::db10(meanSquare(x) / w["meanSquare"].toDouble());
    qInfo("mean square %+.4f dB from 1/3 (tolerance %.4f dB)", msDb, w["meanSquareToleranceDb"].toDouble());
    QVERIFY2(std::abs(msDb) <= w["meanSquareToleranceDb"].toDouble(), qPrintable(QString::number(msDb)));

    const auto psd = osmtest::welchPsd(x, static_cast<size_t>(ref["fftSize"].toInt()), kFs);
    const auto r = checkBands(psd, w["bands"].toArray());
    QVERIFY2(r.failures.isEmpty(), qPrintable(r.failures.join("; ")));
}

// Voss-McCartney with 12 rows plus white: its exact expected spectrum
// (generate.py) falls -3.106 dB/octave between 62.5 Hz and 8 kHz with
// +-0.17 dB ripple, i.e. 0.096 dB/octave steeper than ideal pink (-3.010).
// Asserted: every octave band within its 4.5 sd tolerance of that spectrum,
// the mean square (1/39), and the least-squares slope over 62.5 Hz .. 8 kHz
// within 4.5 sd of -3.106 dB/octave (sd 0.0087 from the band variances).
void TestGenerators::pinkFallsThreeDbPerOctave()
{
    OSM_LOAD_REFERENCE(ref, "generators.json");
    PinkNoise pink(m_thread.get());
    pink.setSamplerate(kFs);
    // Skip one full update cycle of the slowest row (4096 samples) so every
    // row holds a random value, as in steady state.
    const auto x = pull(pink, static_cast<size_t>(ref["samples"].toDouble()), 8192);

    QVERIFY2(peakAbs(x) <= 1.0, qPrintable(QString::number(peakAbs(x))));
    const auto p = ref["pink"].toObject();
    const double msDb = osmtest::db10(meanSquare(x) / p["meanSquare"].toDouble());
    qInfo("mean square %+.4f dB from 1/39 (tolerance %.4f dB)", msDb, p["meanSquareToleranceDb"].toDouble());
    QVERIFY2(std::abs(msDb) <= p["meanSquareToleranceDb"].toDouble(), qPrintable(QString::number(msDb)));

    const auto psd = osmtest::welchPsd(x, static_cast<size_t>(ref["fftSize"].toInt()), kFs);
    const auto r = checkBands(psd, p["bands"].toArray());
    QVERIFY2(r.failures.isEmpty(), qPrintable(r.failures.join("; ")));

    std::vector<double> xs, ys;
    for (size_t i = 0; i < r.centres.size(); ++i) {
        if (r.centres[i] > 60 && r.centres[i] < 9000) {
            xs.push_back(std::log2(r.centres[i]));
            ys.push_back(r.levelsDb[i]);
        }
    }
    double mx = 0, my = 0;
    for (size_t i = 0; i < xs.size(); ++i) {
        mx += xs[i];
        my += ys[i];
    }
    mx /= xs.size();
    my /= ys.size();
    double sxy = 0, sxx = 0;
    for (size_t i = 0; i < xs.size(); ++i) {
        sxy += (xs[i] - mx) * (ys[i] - my);
        sxx += (xs[i] - mx) * (xs[i] - mx);
    }
    const double slope = sxy / sxx;
    const double expect = p["slopeDbPerOctave"].toDouble();
    const double tol = 4.5 * p["slopeSd"].toDouble();
    qInfo("slope %.4f dB/octave, expected %.4f +- %.4f (ideal pink %.4f)", slope, expect, tol,
          p["idealSlope"].toDouble());
    QVERIFY2(std::abs(slope - expect) <= tol, qPrintable(QString::number(slope)));
}

// GeneratorThread::setGain(dB) reaches the generator through gainChanged;
// the linear factor 10^(dB/20) scales every sample. Two WhiteNoise
// generators produce the same sequence (same default seed); one exists when
// the gain changes, the other is created afterwards and keeps unity gain.
// The ratio is exact up to the float rounding of each product (2^-24
// relative per sample, x2 for the comparison). GeneratorThread starts at
// -6 dB, so a different value is used to make it emit.
void TestGenerators::gainFollowsGenerator()
{
    const float defaultGain = m_thread->gain();
    WhiteNoise attenuated(m_thread.get());
    m_thread->setGain(-12.f);
    WhiteNoise reference(m_thread.get());
    const double factor = std::pow(10.0, -12.0 / 20);
    const auto a = pull(attenuated, 1000);
    const auto b = pull(reference, 1000);
    m_thread->setGain(defaultGain);
    for (size_t i = 0; i < a.size(); ++i) {
        const double expect = factor * b[i];
        if (std::abs(a[i] - expect) > 2 * kEpsF * std::abs(expect)) {
            QFAIL(qPrintable(QString("sample %1: %2, expected %3").arg(i).arg(a[i]).arg(expect)));
        }
    }
}

// SinNoise: sin(phase) with the phase advanced before each sample, so sample
// n (from 0) is sin(2 pi f (n + 1) / fs). The phase is accumulated in double
// (error < 1e-10 rad over 1 s) and the output rounded to float, so the
// tolerance is 2^-23 (twice the float rounding of a value <= 1).
void TestGenerators::sineTone()
{
    SinNoise sine(m_thread.get());
    sine.setSamplerate(kFs);
    const auto x = pull(sine, kFs);
    double worst = 0;
    for (int n = 0; n < kFs; ++n) {
        const double expect = std::sin(2 * M_PI * 1000.0 * (n + 1) / kFs);
        worst = std::max(worst, std::abs(x[static_cast<size_t>(n)] - expect));
    }
    qInfo("max |error| %.3g (tolerance %.3g)", worst, 2 * kEpsF);
    QVERIFY2(worst <= 2 * kEpsF, qPrintable(QString::number(worst)));
}

// GeneratorThread::setFrequency reaches SinNoise through frequencyChanged.
void TestGenerators::sineFollowsGeneratorFrequency()
{
    SinNoise sine(m_thread.get());
    sine.setSamplerate(kFs);
    m_thread->setFrequency(440);
    const auto x = pull(sine, 4800);
    double worst = 0;
    for (int n = 0; n < 4800; ++n) {
        worst = std::max(worst, std::abs(x[static_cast<size_t>(n)] - std::sin(2 * M_PI * 440.0 * (n + 1) / kFs)));
    }
    m_thread->setFrequency(1000);
    QVERIFY2(worst <= 2 * kEpsF, qPrintable(QString::number(worst)));
}

// Exponential sweep from f1 = 20 Hz to f2 = 20 kHz over T = 1 s:
//   phase(t) = 2 pi f1 T / ln(f2/f1) * (exp(ln(f2/f1) t / T) - 1),
// instantaneous frequency f1 * (f2/f1)^(t/T): matching it sample by sample
// shows the sweep covers 20 Hz .. 20 kHz. OSM evaluates the phase in float
// (ln in float, products rounded to float), so the phase error is bounded by
// ~4 roundings relative to |phase| (up to 1.8e4 rad at t = T, i.e. 4.3e-3
// rad); tolerance per sample 4 * 2^-24 * |phase| + 2^-23.
void TestGenerators::sweepMatchesExponentialSweep()
{
    SinSweep sweep(m_thread.get());
    sweep.setSamplerate(kFs);
    const double f1 = 20, f2 = 20000, T = 1;
    const double k = std::log(f2 / f1);
    const auto x = pull(sweep, kFs);
    double worstRatio = 0, worstAbs = 0;
    for (int n = 0; n < kFs; ++n) {
        const double t = double(n) / kFs;
        const double phase = 2 * M_PI * f1 * T / k * (std::exp(k * t / T) - 1);
        const double tol = 4 * kEpsF * std::abs(phase) + 2 * kEpsF;
        const double err = std::abs(x[static_cast<size_t>(n)] - std::sin(phase));
        worstRatio = std::max(worstRatio, err / tol);
        worstAbs = std::max(worstAbs, err);
        if (err > tol) {
            QFAIL(qPrintable(QString("sample %1 (t = %2 s): %3, expected %4, tolerance %5")
                             .arg(n).arg(t).arg(x[static_cast<size_t>(n)]).arg(std::sin(phase)).arg(tol)));
        }
    }
    qInfo("max |error| %.3g, max error/tolerance %.2f", worstAbs, worstRatio);
}

// After `duration` the sweep starts again from phase 0. The time is
// accumulated as a double sum of 1/fs, so the restart lands at sample 48000
// or one sample later depending on rounding; both are accepted.
void TestGenerators::sweepRestartsAfterDuration()
{
    SinSweep sweep(m_thread.get());
    sweep.setSamplerate(kFs);
    const auto x = pull(sweep, kFs + 4);
    // Sample 0 is sin(0) = 0 and sample 1 is sin(phase(1/fs)); find the
    // restart as the first repeat of that pair.
    int restart = -1;
    for (int n = kFs - 2; n <= kFs + 2; ++n) {
        if (x[static_cast<size_t>(n)] == x[0] && x[static_cast<size_t>(n) + 1] == x[1]) {
            restart = n;
            break;
        }
    }
    qInfo("sweep restarts at sample %d", restart);
    QVERIFY2(restart == kFs || restart == kFs + 1, qPrintable(QString::number(restart)));
}

// Start, end and duration follow the GeneratorThread's settings.
void TestGenerators::sweepFollowsGeneratorSettings()
{
    SinSweep sweep(m_thread.get());
    sweep.setSamplerate(kFs);
    m_thread->setStartFrequency(100);
    m_thread->setEndFrequency(10000);
    m_thread->setDuration(0.5f);
    const double f1 = 100, f2 = 10000, T = 0.5, k = std::log(f2 / f1);
    const auto x = pull(sweep, kFs / 2);
    m_thread->setStartFrequency(20);
    m_thread->setEndFrequency(20000);
    m_thread->setDuration(1.f);
    for (int n = 0; n < kFs / 2; ++n) {
        const double t = double(n) / kFs;
        const double phase = 2 * M_PI * f1 * T / k * (std::exp(k * t / T) - 1);
        const double tol = 4 * kEpsF * std::abs(phase) + 2 * kEpsF;
        if (std::abs(x[static_cast<size_t>(n)] - std::sin(phase)) > tol) {
            QFAIL(qPrintable(QString("sample %1: %2, expected %3").arg(n).arg(x[static_cast<size_t>(n)]).arg(std::sin(phase))));
        }
    }
}

QTEST_GUILESS_MAIN(TestGenerators)
#include "tst_generators.moc"
