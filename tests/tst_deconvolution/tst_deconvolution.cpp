/**
 *  Deconvolution (src/math/deconvolution.cpp): impulse response
 *  h = IFFT(A / B) / N, with A = add()'s first argument (the measured
 *  signal) and B the second (the reference), as Measurement::calculate()
 *  calls it.
 *
 *  Excitation: a periodic multisine with flat magnitude (all bins equal,
 *  random phases, fixed seed), built in double. With a period equal to the
 *  transform size, a circular delay d and gain g give the exact impulse
 *  g * delta[n - d], so the expected result is known without a reference
 *  file. FourierTransform::fast() removes the mean of each windowed input,
 *  so 0 Hz carries no information and Deconvolution sets it to 0: the
 *  recovered impulse is g * (delta[n - d] - 1/N), i.e. it loses its mean. A flat spectrum keeps the division well conditioned in every bin,
 *  which makes the result independent of where small noise bins fall.
 *
 *  Tolerance (requirement, not an error bound): peak within 1e-4 relative of
 *  g (0.0009 dB) and every other sample within 1e-4 * |g| of zero (-80 dB).
 *  That is ten times finer than OSM's 0.01 dB readout. A worst-case float32
 *  bound for an FFT -> divide -> IFFT chain at N = 4096 is far looser than
 *  the actual error (printed by each test, ~1e-6), so it would not catch a
 *  real regression.
 */
#include <cmath>
#include <complex>
#include <limits>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/deconvolution.h"

using osmtest::Random;

namespace {

constexpr unsigned int kN = 4096;
constexpr double kTolerance = 1e-4;

//! Periodic multisine, |X_k| equal for 0 < k < N/2, peak-normalised to 0.5.
std::vector<double> multisine(unsigned int n, uint64_t seed)
{
    Random random(seed);
    std::vector<std::complex<double>> spectrum(n);
    for (unsigned int k = 1; k < n / 2; ++k) {
        spectrum[k] = std::polar(1.0, 2 * M_PI * random.uniform());
        spectrum[n - k] = std::conj(spectrum[k]);
    }
    spectrum[0] = 1.0;              // non-zero mean, like a DC offset at the input
    spectrum[n / 2] = 1.0;
    // inverse DFT via the forward FFT of the conjugate
    for (auto &x : spectrum) {
        x = std::conj(x);
    }
    osmtest::fft(spectrum);
    std::vector<double> x(n);
    double peak = 0;
    for (unsigned int i = 0; i < n; ++i) {
        x[i] = spectrum[i].real();
        peak = std::max(peak, std::abs(x[i]));
    }
    for (auto &v : x) {
        v *= 0.5 / peak;
    }
    return x;
}

struct Result {
    double peakError = 0;       // |h[d] / g - (1 - 1/N)|
    double offPeak = 0;         // max |h[n] / g + 1/N|, n != d
};

//! Feed two periods of (measured = g * reference delayed by d, reference).
void feed(Deconvolution &deconvolution, FourierTransform *forward,
          const std::vector<double> &reference, unsigned int delay, double gain)
{
    for (unsigned int i = 0; i < 2 * kN; ++i) {
        const auto r = static_cast<float>(reference[i % kN]);
        const auto m = static_cast<float>(gain * reference[(i + kN - delay) % kN]);
        deconvolution.add(m, r);
        if (forward) {
            forward->add(m, r);
        }
    }
}

Result evaluate(const Deconvolution &deconvolution, unsigned int delay, double gain)
{
    Result result;
    const double mean = 1.0 / kN;   // removed with the 0 Hz bin, see above
    for (unsigned int i = 0; i < kN; ++i) {
        const double h = deconvolution.get(i);
        if (i == delay) {
            result.peakError = std::abs(h / gain - (1 - mean));
        } else {
            result.offPeak = std::max(result.offPeak, std::abs(h / gain + mean));
        }
    }
    return result;
}

} // namespace

class TestDeconvolution : public QObject
{
    Q_OBJECT

private slots:
    void delayedImpulse_data();
    void delayedImpulse();
    void usesForwardTransformWhenGiven();
    void windowedPeakPosition();
    void nanSampleIsReadAsZero();
};

void TestDeconvolution::delayedImpulse_data()
{
    QTest::addColumn<unsigned int>("delay");
    QTest::addColumn<double>("gain");
    QTest::newRow("d=0 g=1") << 0u << 1.0;
    QTest::newRow("d=37 g=1") << 37u << 1.0;
    QTest::newRow("d=500 g=-1") << 500u << -1.0;
    QTest::newRow("d=2047 g=0.5") << 2047u << 0.5;
    QTest::newRow("d=4095 g=0.01") << 4095u << 0.01;
}

void TestDeconvolution::delayedImpulse()
{
    QFETCH(unsigned int, delay);
    QFETCH(double, gain);
    const auto reference = multisine(kN, 21);

    Deconvolution deconvolution;
    deconvolution.setSize(kN);
    feed(deconvolution, nullptr, reference, delay, gain);
    deconvolution.transform(nullptr);

    QCOMPARE(deconvolution.maxIndex(), delay);
    const auto r = evaluate(deconvolution, delay, gain);
    qInfo("peak error %.3g, max off-peak %.3g (tolerance %.0e)", r.peakError, r.offPeak, kTolerance);
    QVERIFY2(r.peakError <= kTolerance, qPrintable(QString::number(r.peakError)));
    QVERIFY2(r.offPeak <= kTolerance, qPrintable(QString::number(r.offPeak)));
}

// Measurement passes its own Fast transform in; the result must be the same
// as when Deconvolution transforms internally (same input, same window).
void TestDeconvolution::usesForwardTransformWhenGiven()
{
    const auto reference = multisine(kN, 22);
    const unsigned int delay = 123;
    const double gain = 0.8;

    FourierTransform forward(kN);
    forward.setType(FourierTransform::Fast);
    forward.prepare();
    Deconvolution internal, external;
    internal.setSize(kN);
    external.setSize(kN);
    feed(external, &forward, reference, delay, gain);
    feed(internal, nullptr, reference, delay, gain);
    forward.transform();
    external.transform(&forward);
    internal.transform(nullptr);

    QCOMPARE(external.maxIndex(), delay);
    for (unsigned int i = 0; i < kN; ++i) {
        QCOMPARE(external.get(i), internal.get(i));     // same float operations
    }
}

// With a Hann window the ratio of windowed spectra is no longer exact, so
// only the peak position is asserted.
void TestDeconvolution::windowedPeakPosition()
{
    const auto reference = multisine(kN, 23);
    Deconvolution deconvolution;
    deconvolution.setSize(kN);
    deconvolution.setWindowFunctionType(WindowFunction::Hann);
    for (unsigned int delay : {10u, 300u}) {
        feed(deconvolution, nullptr, reference, delay, 1.0);
        deconvolution.transform(nullptr);
        QCOMPARE(deconvolution.maxIndex(), delay);
    }
}

// A NaN sample spreads to every bin; get() is meant to return 0 for NaN
// (Measurement feeds get() into averaging and the impulse plot).
// #138 (fixed): on Windows the check was `x / 0.f == x`, false for NaN.
void TestDeconvolution::nanSampleIsReadAsZero()
{
    const auto reference = multisine(kN, 24);
    Deconvolution deconvolution;
    deconvolution.setSize(kN);
    feed(deconvolution, nullptr, reference, 5, 1.0);
    deconvolution.add(std::numeric_limits<float>::quiet_NaN(), 0.1f);
    deconvolution.transform(nullptr);

    const float value = deconvolution.get(5);
    QVERIFY2(value == 0.f, qPrintable(QString("get() returned %1").arg(double(value))));
}

QTEST_GUILESS_MAIN(TestDeconvolution)
#include "tst_deconvolution.moc"
