/**
 *  FourierTransform (src/math/fouriertransform.cpp).
 *
 *  Conventions pinned by these tests (they are what the rest of OSM relies on):
 *    - Fast forward transform uses the e^{+i 2 pi k n / N} kernel and divides
 *      by N, so a cosine A cos(2 pi k n / N + phi) gives af(k) = A/2 e^{-i phi}.
 *      (numpy/scipy use e^{-i...}; OSM's phase sign is the opposite.)
 *    - The window is normalised by its mean (coherent gain), so a tone keeps
 *      magnitude A/2 under any window.
 *    - The log ("LTW") transform returns i * conj(sum x w e^{-i...}) per bin:
 *      the magnitude is A/2 at a bin centre and the B/A channel ratio has the
 *      same phase convention as the Fast transform (a delay of B gives
 *      phase +2 pi f d / fs in both).
 *
 *  Float32 error model used for every tolerance below. The Fast transform
 *  builds twiddles by repeated multiplication (w *= wlen), up to N/2 times
 *  per stage, and runs log2(N) butterfly stages. Both errors are bounded by
 *  (N/2 * 2 + log2 N) * eps * max|x| per output bin, eps = 2^-24 (round-to-
 *  nearest unit roundoff ~5.96e-8), i.e. ~6.2e-5 * max|x| for N = 1024. This
 *  is a worst-case bound, so it holds on any IEEE-754 float32 platform
 *  (SSE or NEON) regardless of summation order, and it is still four orders
 *  of magnitude below the effect of a convention change (sign, scale,
 *  bin offset), which moves results by ~A.
 */
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/fouriertransform.h"

using osmtest::Random;

namespace {

constexpr double kEps = 5.9604644775390625e-8;      // 2^-24
constexpr unsigned int kN = 1024;
constexpr unsigned int kLog2N = 10;

//! Worst-case float32 error per output bin of an N-point Fast transform.
double fastBound(unsigned int n, unsigned int log2n, double maxAbs)
{
    return (static_cast<double>(n) + log2n) * kEps * maxAbs;
}

std::complex<double> toStd(const Complex &c)
{
    return {c.real, c.imag};
}

void feed(FourierTransform &ft, const std::vector<float> &a, const std::vector<float> &b)
{
    for (size_t i = 0; i < a.size(); ++i) {
        ft.add(a[i], b[i]);
    }
}

std::vector<float> cosine(unsigned int n, double cyclesPerSample, double amplitude, double phase)
{
    std::vector<float> x(n);
    for (unsigned int i = 0; i < n; ++i) {
        x[i] = static_cast<float>(amplitude * std::cos(2.0 * M_PI * cyclesPerSample * i + phase));
    }
    return x;
}

std::vector<float> uniformNoise(unsigned int n, uint64_t seed)
{
    Random random(seed);
    std::vector<float> x(n);
    for (auto &v : x) {
        v = static_cast<float>(2.0 * random.uniform() - 1.0);
    }
    return x;
}

double meanOf(const std::vector<double> &x)
{
    double s = 0;
    for (double v : x) {
        s += v;
    }
    return s / static_cast<double>(x.size());
}

//! Independent periodic window (z = 2 pi k / N), double precision.
double hann(unsigned int k, unsigned int n)
{
    return 0.5 - 0.5 * std::cos(2.0 * M_PI * k / n);
}

} // namespace

class TestFourierTransform : public QObject
{
    Q_OBJECT

private slots:
    void exactBinCosine_data();
    void exactBinCosine();
    void parseval_data();
    void parseval();
    void roundTrip();
    void singleChannelReverseMatchesReverse();
    void ultrafastMatchesFast();
    void fastFrequencies();
    void frequencyToIndex();
    void dcRemovalLeavesOtherBins();
    void dcRemovalZeroesDcBin();

    void logFrequencies();
    void logToneMagnitude_data();
    void logToneMagnitude();
    void logChannelRatioMatchesFast();
};

// --------------------------------------------------------------------- Fast

void TestFourierTransform::exactBinCosine_data()
{
    QTest::addColumn<int>("window");
    QTest::addColumn<unsigned int>("bin");
    QTest::addColumn<double>("amplitude");
    QTest::addColumn<double>("phase");

    for (int window : {int(WindowFunction::Rectangular), int(WindowFunction::Hann)}) {
        const char *wname = window == WindowFunction::Rectangular ? "rect" : "hann";
        QTest::addRow("%s k=37", wname) << window << 37u << 0.8 << 0.6;
        QTest::addRow("%s k=1", wname) << window << 1u << 0.5 << -2.0;
        QTest::addRow("%s k=511", wname) << window << 511u << 1.0 << 1.0;
    }
}

// A cosine at an exact bin: af(k) = A/2 e^{-i phi}. With a rectangular window
// every other bin except 0 is zero; with Hann (mean-normalised), bins k +- 1
// carry -A/4 e^{-i phi} and the rest are zero.
void TestFourierTransform::exactBinCosine()
{
    QFETCH(int, window);
    QFETCH(unsigned int, bin);
    QFETCH(double, amplitude);
    QFETCH(double, phase);

    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.setWindowFunctionType(static_cast<WindowFunction::Type>(window));
    ft.prepare();

    const auto a = cosine(kN, double(bin) / kN, amplitude, phase);
    const auto b = cosine(kN, double(bin) / kN, amplitude / 2, phase + 0.5);
    feed(ft, a, b);
    ft.transform();

    // Mean-normalised Hann peaks at 2: max windowed sample is 2 * A.
    const double maxAbs = amplitude * (window == WindowFunction::Hann ? 2.0 : 1.0);
    const double tolerance = fastBound(kN, kLog2N, maxAbs);

    double worst = 0;
    for (unsigned int k = 1; k < kN; ++k) {
        std::complex<double> expectA = 0, expectB = 0;
        const unsigned int mirror = kN - bin;
        if (k == bin || k == mirror) {
            // bin N-k holds the conjugate (A/2 e^{+i phi})
            const double sign = (k == bin) ? -1.0 : 1.0;
            expectA = std::polar(amplitude / 2, sign * phase);
            expectB = std::polar(amplitude / 4, sign * (phase + 0.5));
        }
        if (window == WindowFunction::Hann) {
            const auto near = [&](unsigned int c) {
                return k == (c + 1) % kN || k == (c + kN - 1) % kN;
            };
            if (near(bin)) {
                expectA += std::polar(-amplitude / 4, -phase);
                expectB += std::polar(-amplitude / 8, -(phase + 0.5));
            }
            if (near(mirror)) {
                expectA += std::polar(-amplitude / 4, phase);
                expectB += std::polar(-amplitude / 8, phase + 0.5);
            }
        }
        const double errA = std::abs(toStd(ft.af(k)) - expectA);
        const double errB = std::abs(toStd(ft.bf(k)) - expectB);
        worst = std::max({worst, errA, errB});
        if (errA > tolerance || errB > tolerance) {
            QFAIL(qPrintable(QString("bin %1: |dA| = %2, |dB| = %3, tolerance %4")
                             .arg(k).arg(errA).arg(errB).arg(tolerance)));
        }
    }
    qInfo("max |error| %.3g (tolerance %.3g)", worst, tolerance);
}

void TestFourierTransform::parseval_data()
{
    QTest::addColumn<int>("window");
    QTest::newRow("rect") << int(WindowFunction::Rectangular);
    QTest::newRow("hann") << int(WindowFunction::Hann);
}

// sum_k |X_k|^2 = (1/N) sum_n |x_n w_n|^2 for the 1/N-normalised DFT, where
// w is the mean-normalised window (computed independently here). Bin 0 is
// left out because OSM's DC removal rewrites it (see dcRemoval* below); its
// energy (the windowed mean squared) is removed from the time-domain side.
// Tolerance: relative 2x the per-bin bound (energy is quadratic).
void TestFourierTransform::parseval()
{
    QFETCH(int, window);
    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.setWindowFunctionType(static_cast<WindowFunction::Type>(window));
    ft.prepare();

    const auto a = uniformNoise(kN, 1);
    const auto b = uniformNoise(kN, 2);
    feed(ft, a, b);
    ft.transform();

    std::vector<double> wa(kN), wb(kN);
    double windowMean = 0;
    for (unsigned int n = 0; n < kN; ++n) {
        windowMean += (window == WindowFunction::Hann ? hann(n, kN) : 1.0);
    }
    windowMean /= kN;
    for (unsigned int n = 0; n < kN; ++n) {
        const double w = (window == WindowFunction::Hann ? hann(n, kN) : 1.0) / windowMean;
        wa[n] = a[n] * w;
        wb[n] = b[n] * w;
    }

    auto timeEnergy = [](const std::vector<double> &x) {
        double e = 0;
        for (double v : x) {
            e += v * v;
        }
        const double m = meanOf(x);
        return e / static_cast<double>(x.size()) - m * m;
    };
    double freqA = 0, freqB = 0;
    for (unsigned int k = 1; k < kN; ++k) {
        freqA += std::norm(toStd(ft.af(k)));
        freqB += std::norm(toStd(ft.bf(k)));
    }
    const double maxAbs = (window == WindowFunction::Hann ? 2.0 : 1.0);
    const double tolerance = 2.0 * fastBound(kN, kLog2N, maxAbs);
    const double relA = std::abs(freqA / timeEnergy(wa) - 1.0);
    const double relB = std::abs(freqB / timeEnergy(wb) - 1.0);
    qInfo("relative energy error A %.3g, B %.3g (tolerance %.3g)", relA, relB, tolerance);
    QVERIFY2(relA <= tolerance, qPrintable(QString::number(relA)));
    QVERIFY2(relB <= tolerance, qPrintable(QString::number(relB)));
}

// Forward then reverse (via set(), which applies the bit-reversal map)
// returns the input, up to the constant OSM's DC removal subtracts, so
// both sides are compared with their own mean removed. Reverse is
// unnormalised (forward divides by N). Tolerance: two transforms, each
// bounded as in the file header, input |x| <= 1.
void TestFourierTransform::roundTrip()
{
    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.prepare();
    const auto a = uniformNoise(kN, 3);
    const auto b = uniformNoise(kN, 4);
    feed(ft, a, b);
    ft.transform();

    std::vector<Complex> fa(kN), fb(kN);
    for (unsigned int k = 0; k < kN; ++k) {
        fa[k] = ft.af(k);
        fb[k] = ft.bf(k);
    }
    for (unsigned int k = 0; k < kN; ++k) {
        ft.set(k, fa[k], fb[k]);
    }
    ft.reverse();

    std::vector<double> ra(kN), rb(kN), ia(kN), ib(kN);
    for (unsigned int n = 0; n < kN; ++n) {
        ra[n] = ft.af(n).real;
        rb[n] = ft.bf(n).real;
        ia[n] = a[n];
        ib[n] = b[n];
    }
    const double mra = meanOf(ra), mrb = meanOf(rb), mia = meanOf(ia), mib = meanOf(ib);
    const double tolerance = 2.0 * fastBound(kN, kLog2N, 1.0);
    double worst = 0;
    for (unsigned int n = 0; n < kN; ++n) {
        worst = std::max({worst,
                          std::abs((ra[n] - mra) - (ia[n] - mia)),
                          std::abs((rb[n] - mrb) - (ib[n] - mib)),
                          std::abs(double(ft.af(n).imag)),
                          std::abs(double(ft.bf(n).imag))});
    }
    qInfo("max |error| %.3g (tolerance %.3g)", worst, tolerance);
    QVERIFY2(worst <= tolerance, qPrintable(QString::number(worst)));
}

// transformSingleChannel() (default reverse = true) is used for impulse
// responses; it must agree with reverse() on channel A. Both use the same
// float operations in the same order, so the tolerance is the per-bin bound
// of one transform rather than zero, which leaves room for compilers to
// schedule the two (separately written) loops differently.
void TestFourierTransform::singleChannelReverseMatchesReverse()
{
    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.prepare();
    const auto a = uniformNoise(kN, 5);
    const auto b = uniformNoise(kN, 6);
    feed(ft, a, b);
    ft.transform();
    std::vector<Complex> fa(kN), fb(kN);
    for (unsigned int k = 0; k < kN; ++k) {
        fa[k] = ft.af(k);
        fb[k] = ft.bf(k);
    }

    for (unsigned int k = 0; k < kN; ++k) {
        ft.set(k, fa[k], fb[k]);
    }
    ft.reverse();
    std::vector<Complex> viaReverse(kN);
    for (unsigned int n = 0; n < kN; ++n) {
        viaReverse[n] = ft.af(n);
    }

    for (unsigned int k = 0; k < kN; ++k) {
        ft.set(k, fa[k], fb[k]);
    }
    ft.transformSingleChannel();
    const double tolerance = fastBound(kN, kLog2N, 1.0);
    double worst = 0;
    for (unsigned int n = 0; n < kN; ++n) {
        worst = std::max(worst, std::abs(toStd(ft.af(n)) - toStd(viaReverse[n])));
    }
    qInfo("max |difference| %.3g (tolerance %.3g)", worst, tolerance);
    QVERIFY2(worst <= tolerance, qPrintable(QString::number(worst)));
}

// ufast() is documented as computing only what the forward spectrum needs.
// Bins below N/2 must be identical to transform(): same operations, so the
// comparison is exact. (Today ufast() computes every bin; its early exit
// can never trigger. That is not a measurement error, so it is not asserted.)
void TestFourierTransform::ultrafastMatchesFast()
{
    FourierTransform fast(kN), ultra(kN);
    for (auto *ft : {&fast, &ultra}) {
        ft->setType(FourierTransform::Fast);
        ft->setWindowFunctionType(WindowFunction::Hann);
        ft->prepare();
    }
    const auto a = uniformNoise(kN, 7);
    const auto b = uniformNoise(kN, 8);
    feed(fast, a, b);
    feed(ultra, a, b);
    fast.transform();
    ultra.ufast();
    for (unsigned int k = 0; k < kN / 2; ++k) {
        QCOMPARE(ultra.af(k).real, fast.af(k).real);
        QCOMPARE(ultra.af(k).imag, fast.af(k).imag);
        QCOMPARE(ultra.bf(k).real, fast.bf(k).real);
        QCOMPARE(ultra.bf(k).imag, fast.bf(k).imag);
    }
}

// N/2 bin frequencies k * fs / N. For power-of-two N, fs / N is exact in
// float and the float product is correctly rounded, so each value must equal
// k * fs / N rounded once to float: comparison is exact.
void TestFourierTransform::fastFrequencies()
{
    for (unsigned int fs : {44100u, 48000u, 96000u}) {
        for (unsigned int n : {1024u, 16384u}) {
            FourierTransform ft(n);
            ft.setType(FourierTransform::Fast);
            ft.setSampleRate(fs);
            ft.prepare();
            const auto f = ft.getFrequencies();
            QCOMPARE(f.size(), size_t(n / 2));
            for (unsigned int k = 0; k < n / 2; ++k) {
                const float expect = static_cast<float>(double(k) * fs / n);
                if (f[k] != expect) {
                    QFAIL(qPrintable(QString("fs %1 N %2 bin %3: %4 != %5")
                                     .arg(fs).arg(n).arg(k).arg(double(f[k]), 0, 'g', 12).arg(double(expect), 0, 'g', 12)));
                }
            }
        }
    }
}

// f2i() truncates f * N / fs (double arithmetic, exact for these inputs).
void TestFourierTransform::frequencyToIndex()
{
    FourierTransform ft(16384);
    QCOMPARE(ft.f2i(1000.0, 48000), 341L);          // 341.33
    for (long k : {0L, 1L, 100L, 8191L}) {
        const double centre = double(k) * 48000 / 16384;
        QCOMPARE(ft.f2i(centre, 48000), k);
        if (k > 0) {
            QCOMPARE(ft.f2i(centre - 0.01, 48000), k - 1);
        }
    }
}

// The DC removal in fast() subtracts one constant from every sample, which
// can only change bin 0: all other bins must be untouched. The offset is
// 1/N so that the constant actually subtracted (the windowed sum, ~1; see
// U1) keeps max|x| at ~1.5. Tolerance as for exactBinCosine with that
// max|x|.
void TestFourierTransform::dcRemovalLeavesOtherBins()
{
    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.prepare();
    auto a = cosine(kN, 37.0 / kN, 0.5, 0.3);
    for (auto &v : a) {
        v += 1.0f / kN;
    }
    feed(ft, a, a);
    ft.transform();
    const double tolerance = fastBound(kN, kLog2N, 1.5 + 1.0 / kN);
    double worst = 0;
    for (unsigned int k = 1; k < kN; ++k) {
        std::complex<double> expect = 0;
        if (k == 37) {
            expect = std::polar(0.25, -0.3);
        } else if (k == kN - 37) {
            expect = std::polar(0.25, 0.3);
        }
        worst = std::max(worst, std::abs(toStd(ft.af(k)) - expect));
    }
    qInfo("max |error| %.3g (tolerance %.3g)", worst, tolerance);
    QVERIFY2(worst <= tolerance, qPrintable(QString::number(worst)));
}

// Intended behaviour (the code integrates the windowed input and subtracts
// it from every sample): remove the mean so bin 0 is ~0. Actual: the sum,
// not the mean, is subtracted, so bin 0 = mean - sum = -(N - 1) * mean and
// every sample is offset by N * mean before the transform. Untracked U1.
// Tolerance: the per-bin bound for max|x| = 0.25.
void TestFourierTransform::dcRemovalZeroesDcBin()
{
    FourierTransform ft(kN);
    ft.setType(FourierTransform::Fast);
    ft.prepare();
    std::vector<float> a(kN, 0.25f);
    feed(ft, a, a);
    ft.transform();
    const double dc = std::abs(toStd(ft.af(0)));
    qInfo("|bin 0| = %.6g for a constant 0.25 input (N = %u)", dc, kN);
    OSM_EXPECT_FAIL_UNTRACKED("", "U1");
    QVERIFY2(dc <= fastBound(kN, kLog2N, 0.25), qPrintable(QString("|bin 0| = %1").arg(dc)));
}

// ---------------------------------------------------------------------- Log

// Characterisation of the 264 LTW bin frequencies at 48 kHz.
// Tolerance per bin (from the reference): 1/offset + 1/N relative, which
// absorbs a one-step difference in pow()-then-truncate between libms.
void TestFourierTransform::logFrequencies()
{
    OSM_LOAD_REFERENCE(ref, "fft_log.json");
    FourierTransform ft;
    ft.setType(FourierTransform::Log);
    ft.setSampleRate(ref["sampleRate"].toInt());
    ft.prepare();
    const auto f = ft.getFrequencies();
    const auto expect = osmtest::toVector(ref["frequencies"]);
    const auto tolerance = osmtest::toVector(ref["relativeTolerance"]);
    QCOMPARE(f.size(), expect.size());
    int exact = 0;
    for (size_t i = 0; i < f.size(); ++i) {
        const double rel = std::abs(f[i] / expect[i] - 1.0);
        if (rel > tolerance[i]) {
            QFAIL(qPrintable(QString("bin %1: %2 Hz, expected %3 Hz").arg(i).arg(f[i]).arg(expect[i])));
        }
        exact += (rel < 1e-6);
    }
    qInfo("%d of %zu frequencies match to 1e-6", exact, f.size());
}

void TestFourierTransform::logToneMagnitude_data()
{
    QTest::addColumn<int>("window");
    QTest::addColumn<int>("bin");
    for (int window : {int(WindowFunction::Rectangular), int(WindowFunction::Hann)}) {
        const char *wname = window == WindowFunction::Rectangular ? "rect" : "hann";
        for (int bin : {0, 60, 131, 200, 263}) {
            QTest::addRow("%s bin %d", wname, bin) << window << bin;
        }
    }
}

// A cosine at a bin's own centre frequency (getFrequencies()) reads A/2.
// Tolerance per bin, float32 worst case: the bin sums N products
// sequentially (N * eps relative) and evaluates its basis at float phase
// arguments up to 2 pi * cycles, whose rounding shifts each term's phase by
// at most 2 pi * cycles * eps (relative magnitude error <= that angle).
// N and cycles come from the reference; at bin 0 the bound is 0.4% (N =
// 65536), at bin 263 it is 0.006%.
void TestFourierTransform::logToneMagnitude()
{
    QFETCH(int, window);
    QFETCH(int, bin);
    OSM_LOAD_REFERENCE(ref, "fft_log.json");
    const auto lengths = osmtest::toVector(ref["windowLength"]);
    const auto cycles = osmtest::toVector(ref["cycles"]);
    const unsigned int fs = 48000;

    FourierTransform ft;
    ft.setType(FourierTransform::Log);
    ft.setSampleRate(fs);
    ft.setWindowFunctionType(static_cast<WindowFunction::Type>(window));
    ft.prepare();
    const double f = ft.getFrequencies()[bin];
    const double amplitude = 0.7;
    const auto a = cosine(ft.size(), f / fs, amplitude, 0.4);
    const auto b = cosine(ft.size(), f / fs, amplitude / 2, 1.1);
    feed(ft, a, b);
    ft.transform();

    const double magA = std::abs(toStd(ft.af(bin)));
    const double magB = std::abs(toStd(ft.bf(bin)));
    const double windowPeak = (window == WindowFunction::Hann ? 2.0 : 1.0);
    const double tolerance = (lengths[bin] * windowPeak + 2 * M_PI * cycles[bin]) * kEps;
    const double relA = std::abs(magA / (amplitude / 2) - 1);
    const double relB = std::abs(magB / (amplitude / 4) - 1);
    qInfo("f = %.3f Hz: relative error A %.3g, B %.3g (tolerance %.3g)", f, relA, relB, tolerance);
    QVERIFY2(relA <= tolerance, qPrintable(QString::number(relA)));
    QVERIFY2(relB <= tolerance, qPrintable(QString::number(relB)));
}

// B is A delayed by d samples. With OSM's e^{+i} kernel the ratio B/A has
// phase +2 pi f d / fs (numpy's convention would give the opposite sign).
// Both transforms must agree on this, since the app mixes them (FFT and LTW
// modes feed the same downstream code); the log transform's i * conj(.)
// form cancels in the ratio. Tolerance: the per-bin relative magnitude
// bound of each transform, applied as an angle (radians), x2 for a ratio of
// two channels; for the Fast transform the absolute bound is divided by the
// bin magnitude (0.25).
void TestFourierTransform::logChannelRatioMatchesFast()
{
    const unsigned int fs = 48000;
    const int delay = 5;
    FourierTransform log;
    log.setType(FourierTransform::Log);
    log.setSampleRate(fs);
    log.prepare();
    const int bin = 131;
    const double f = log.getFrequencies()[bin];
    const auto a = cosine(log.size() + delay, f / fs, 0.5, 0.0);
    std::vector<float> aa(a.begin() + delay, a.end()), bb(a.begin(), a.end() - delay);
    feed(log, aa, bb);
    log.transform();
    OSM_LOAD_REFERENCE(ref, "fft_log.json");
    const double logTol = 2 * (osmtest::toVector(ref["windowLength"])[bin]
                               + 2 * M_PI * osmtest::toVector(ref["cycles"])[bin]) * kEps;
    const double logPhase = std::arg(toStd(log.bf(bin)) / toStd(log.af(bin)));
    const double expect = 2 * M_PI * f * delay / fs;
    const double logErr = std::abs(std::remainder(logPhase - expect, 2 * M_PI));

    FourierTransform fast(kN);
    fast.setType(FourierTransform::Fast);
    fast.setSampleRate(fs);
    fast.prepare();
    const unsigned int k = 37;
    const auto c = cosine(kN + delay, double(k) / kN, 0.5, 0.0);
    std::vector<float> ca(c.begin() + delay, c.end()), cb(c.begin(), c.end() - delay);
    feed(fast, ca, cb);
    fast.transform();
    const double fastPhase = std::arg(toStd(fast.bf(k)) / toStd(fast.af(k)));
    const double fastExpect = 2 * M_PI * double(k) * delay / kN;
    const double fastErr = std::abs(std::remainder(fastPhase - fastExpect, 2 * M_PI));
    const double fastTol = 2 * fastBound(kN, kLog2N, 0.5) / 0.25;

    qInfo("phase error log %.3g rad (tol %.3g), fast %.3g rad (tol %.3g)", logErr, logTol, fastErr, fastTol);
    QVERIFY2(logErr <= logTol, qPrintable(QString::number(logErr)));
    QVERIFY2(fastErr <= fastTol, qPrintable(QString::number(fastErr)));
}

QTEST_GUILESS_MAIN(TestFourierTransform)
#include "tst_fouriertransform.moc"
