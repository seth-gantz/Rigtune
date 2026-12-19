/**
 *  Coherence (src/math/coherence.cpp), driven end to end through
 *  FourierTransform exactly as Measurement does: B is the reference channel
 *  (Grr from bf), A the measurement (Gmm from af), result
 *  gamma = |sum conj(B) A| / sqrt(sum |B|^2 * sum |A|^2) over the last
 *  `depth` frames (gamma, not gamma^2).
 *
 *  Input: independent white Gaussian frames of N = 4096 samples with a
 *  rectangular window, so bins 1 .. N/2-1 are independent complex Gaussian
 *  variables and each test averages gamma over 2047 bins.
 *
 *  Precision: both square roots use the hardware reciprocal-square-root
 *  estimate, x * rsqrt(x). Its relative error is <= 1.5 * 2^-12 on x86 (SSE
 *  rsqrtps, Intel SDM) and <= 2^-8 on ARM (NEON vrsqrteq_f32, 8-bit
 *  estimate). gamma is a ratio of two such roots, so its relative error is
 *  bounded by 2r, r being that per-root bound; this is used as the
 *  tolerance for exact cases and added to the statistical ones.
 */
#include <cmath>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/coherence.h"

using osmtest::Random;

namespace {

constexpr unsigned int kN = 4096;
constexpr size_t kDepth = 64;
constexpr unsigned int kFirstBin = 1, kLastBin = kN / 2 - 1;   // inclusive
constexpr double kRsqrtRelError = osmtest::kArmSimd ? 1.0 / 256 : 1.5 / 4096;
constexpr double kGammaRelError = 2 * kRsqrtRelError;

struct Rig {
    FourierTransform ft{kN};
    Coherence coherence;
    std::vector<Abstract::Data::FTData> out{kN};

    Rig()
    {
        ft.setType(FourierTransform::Fast);
        ft.prepare();
        coherence.setSize(kN);
        coherence.setDepth(kDepth);
    }

    //! one frame: a = measurement (channel A), b = reference (channel B)
    void frame(const std::vector<float> &a, const std::vector<float> &b)
    {
        for (unsigned int i = 0; i < kN; ++i) {
            ft.add(a[i], b[i]);
        }
        ft.transform();
        coherence.calculate(out.data(), &ft);
    }

    double meanGamma() const
    {
        double s = 0;
        for (unsigned int k = kFirstBin; k <= kLastBin; ++k) {
            s += out[k].coherence;
        }
        return s / (kLastBin - kFirstBin + 1);
    }
};

std::vector<float> gaussian(Random &random, double sd = 0.1)
{
    std::vector<float> x(kN);
    for (auto &v : x) {
        v = static_cast<float>(sd * random.gauss());
    }
    return x;
}

} // namespace

class TestCoherence : public QObject
{
    Q_OBJECT

private slots:
    void identicalIsOne();
    void scaledAndInvertedIsOne();
    void independentMatchesNullDistribution();
    void halfPowerNoise();
    void silentInputIsNaN();
};

// A == B: gamma = 1 in every bin. Tolerance: the rsqrt bound (see header).
void TestCoherence::identicalIsOne()
{
    Rig rig;
    Random random(11);
    for (size_t f = 0; f < kDepth; ++f) {
        const auto x = gaussian(random);
        rig.frame(x, x);
    }
    double worst = 0;
    for (unsigned int k = kFirstBin; k <= kLastBin; ++k) {
        worst = std::max(worst, std::abs(double(rig.out[k].coherence) - 1.0));
    }
    qInfo("max |gamma - 1| = %.3g (tolerance %.3g)", worst, kGammaRelError);
    QVERIFY2(worst <= kGammaRelError, qPrintable(QString::number(worst)));
}

// A linear relation (gain -0.25) is fully coherent as well. The scaling is
// exact in float, so the same tolerance applies.
void TestCoherence::scaledAndInvertedIsOne()
{
    Rig rig;
    Random random(12);
    for (size_t f = 0; f < kDepth; ++f) {
        const auto b = gaussian(random);
        std::vector<float> a(kN);
        for (unsigned int i = 0; i < kN; ++i) {
            a[i] = -0.25f * b[i];
        }
        rig.frame(a, b);
    }
    double worst = 0;
    for (unsigned int k = kFirstBin; k <= kLastBin; ++k) {
        worst = std::max(worst, std::abs(double(rig.out[k].coherence) - 1.0));
    }
    qInfo("max |gamma - 1| = %.3g (tolerance %.3g)", worst, kGammaRelError);
    QVERIFY2(worst <= kGammaRelError, qPrintable(QString::number(worst)));
}

// Independent A and B: gamma^2 ~ Beta(1, D - 1), E[gamma] = 0.1110 for
// D = 64 (reference). The first `depth` frames are identical (gamma = 1),
// so the result is only right if they have all left the ring buffer.
// Tolerance: 4 standard errors of a 2047-bin mean, plus the rsqrt bound
// applied to the expected value.
void TestCoherence::independentMatchesNullDistribution()
{
    OSM_LOAD_REFERENCE(ref, "coherence.json");
    QCOMPARE(ref["depth"].toInt(), int(kDepth));
    const double expectMean = ref["null"].toObject()["mean"].toDouble();
    const double sd = ref["null"].toObject()["sd"].toDouble();

    Rig rig;
    Random random(13);
    for (size_t f = 0; f < kDepth; ++f) {
        const auto x = gaussian(random);
        rig.frame(x, x);
    }
    for (size_t f = 0; f < 2 * kDepth; ++f) {
        const auto a = gaussian(random);
        const auto b = gaussian(random);
        rig.frame(a, b);
    }
    const double bins = kLastBin - kFirstBin + 1;
    const double tolerance = 4 * sd / std::sqrt(bins) + kGammaRelError * expectMean;
    const double mean = rig.meanGamma();
    qInfo("mean gamma %.5f, expected %.5f +- %.5f", mean, expectMean, tolerance);
    QVERIFY2(std::abs(mean - expectMean) <= tolerance, qPrintable(QString::number(mean)));
}

// B = reference, A = B + independent noise of equal power: true gamma =
// sqrt(1/2); expected estimate for D = 64 from Monte Carlo (reference).
// Tolerance: 4 standard errors of the bin mean, 3 Monte Carlo standard
// errors (50 000 trials), and the rsqrt bound.
void TestCoherence::halfPowerNoise()
{
    OSM_LOAD_REFERENCE(ref, "coherence.json");
    const auto half = ref["halfPower"].toObject();
    const double expectMean = half["mean"].toDouble();
    const double sd = half["sd"].toDouble();

    Rig rig;
    Random random(14);
    for (size_t f = 0; f < 2 * kDepth; ++f) {
        const auto b = gaussian(random);
        const auto n = gaussian(random);
        std::vector<float> a(kN);
        for (unsigned int i = 0; i < kN; ++i) {
            a[i] = b[i] + n[i];
        }
        rig.frame(a, b);
    }
    const double bins = kLastBin - kFirstBin + 1;
    const double tolerance = 4 * sd / std::sqrt(bins) + 3 * sd / std::sqrt(50000.0)
                             + kGammaRelError * expectMean;
    const double mean = rig.meanGamma();
    qInfo("mean gamma %.5f, expected %.5f +- %.5f (true %.5f)", mean, expectMean, tolerance,
          half["true"].toDouble());
    QVERIFY2(std::abs(mean - expectMean) <= tolerance, qPrintable(QString::number(mean)));
}

// Characterisation: a bin with no energy gives 0 * rsqrt(0) = 0 * inf = NaN,
// not 0. Pinned so a refactor that changes it is a visible decision.
void TestCoherence::silentInputIsNaN()
{
    Rig rig;
    const std::vector<float> zero(kN, 0.f);
    for (size_t f = 0; f < kDepth; ++f) {
        rig.frame(zero, zero);
    }
    QVERIFY(std::isnan(rig.out[100].coherence));
}

QTEST_GUILESS_MAIN(TestCoherence)
#include "tst_coherence.moc"
