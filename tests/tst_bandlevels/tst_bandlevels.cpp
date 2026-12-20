// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  Analysis::bandLevels() (engine/analysis/bandlevels.cpp): the value of each
 *  fractional-octave band, for the frequency plots (ARCHITECTURE T19).
 *
 *  The banding is iterate()'s (tst_ppobands). These tests check what is
 *  computed per band: that each band averages exactly its own bins with
 *  OSM's per-quantity expression, that the RTA level is the mean power (#134),
 *  that a pure delay reads as itself in the group delay, and that a call
 *  allocates nothing once its output vector has grown.
 *
 *  Input: a fake source with FFT bins at i * fs / N and per-bin values drawn
 *  from a fixed-seed generator.
 */
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "abstract/source.h"
#include "analysis/bandlevels.h"
#include "analysis/bands.h"

// Counts heap allocations while `g_counting` is set (noAllocationAfterWarmUp).
namespace {
std::atomic<bool> g_counting {false};
std::atomic<long> g_allocations {0};
}

void *operator new(std::size_t size)
{
    if (g_counting.load(std::memory_order_relaxed)) {
        g_allocations.fetch_add(1, std::memory_order_relaxed);
    }
    if (void *p = std::malloc(size ? size : 1)) {
        return p;
    }
    throw std::bad_alloc();
}

void operator delete(void *p) noexcept
{
    std::free(p);
}

void operator delete(void *p, std::size_t) noexcept
{
    std::free(p);
}

namespace {

using Analysis::Band;
using Analysis::BandQuantity;

class FakeSource : public Abstract::Source
{
public:
    // Every bin gets values from `seed`. With `delayMs` set, the phase is
    // that of a pure delay plus `offset` radians, and the other values are
    // fixed.
    FakeSource(unsigned int fftSize, unsigned int sampleRate, unsigned int seed,
               double delayMs = 0, double offset = 0)
        : Abstract::Source(nullptr)
    {
        std::mt19937 random(seed);
        std::uniform_real_distribution<float> gain(0.05f, 4.f), angle(-3.1f, 3.1f), unit(0.f, 1.f);
        std::vector<FTData> data(fftSize / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            const double f = double(i) * sampleRate / fftSize;
            data[i].frequency = static_cast<float>(f);
            if (delayMs > 0) {
                data[i].phase.polar(static_cast<float>(offset - 2 * M_PI * f * delayMs / 1000));
                data[i].magnitude = 1.f;
                data[i].module = 1.f;
                data[i].coherence = 1.f;
                continue;
            }
            data[i].module = gain(random);
            data[i].magnitude = gain(random);
            data[i].phase.polar(angle(random));
            // below 1, so that the SNR form is finite
            data[i].coherence = 0.999f * unit(random);
            data[i].peakSquared = gain(random);
        }
        setFrequencyDomainData(std::move(data));
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

struct Expected {
    float start, end;
    std::vector<unsigned int> bins;
};

class Helper : public Chart::FrequencyBasedSeriesHelper
{
public:
    explicit Helper(Shared::Source source) : m_source(std::move(source)) {}

    std::vector<Expected> bands(unsigned int ppo)
    {
        std::vector<Expected> result;
        std::vector<unsigned int> pending;
        iterate(ppo, [&](const unsigned int &i) {
            pending.push_back(i);
        }, [&](const float &start, const float &end, const unsigned int &) {
            result.push_back({start, end, pending});
            pending.clear();
        });
        return result;
    }

protected:
    const Shared::Source &source() const override
    {
        return m_source;
    }

private:
    Shared::Source m_source;
};

Shared::Source makeSource(unsigned int fftSize, unsigned int sampleRate, unsigned int seed = 1,
                          double delayMs = 0, double offset = 0)
{
    return Shared::Source(std::make_shared<FakeSource>(fftSize, sampleRate, seed, delayMs, offset));
}

} // namespace

class TestBandLevels : public QObject
{
    Q_OBJECT

private slots:
    void bandsAreIterates_data();
    void bandsAreIterates();
    void bandValueIsMeanOfItsBins_data();
    void bandValueIsMeanOfItsBins();
    void flatSpectrumReadsTheSameAtEverySmoothing_data();
    void flatSpectrumReadsTheSameAtEverySmoothing();
    void constantPhaseReadsItsAngle();
    void groupDelayIsOsmExpression_data();
    void groupDelayIsOsmExpression();
    void pureDelayReadsAsItsGroupDelay_data();
    void pureDelayReadsAsItsGroupDelay();
    void firstGroupDelayBandReadsItsGroupDelay_data();
    void firstGroupDelayBandReadsItsGroupDelay();
    void noAllocationAfterWarmUp();
};

static void addLayouts()
{
    QTest::addColumn<unsigned int>("fftSize");
    QTest::addColumn<unsigned int>("sampleRate");
    QTest::addColumn<unsigned int>("ppo");
    for (unsigned int ppo : {0u, 3u, 12u, 48u}) {
        QTest::addRow("FFT14 48k %u ppo", ppo) << 16384u << 48000u << ppo;
        QTest::addRow("FFT12 44.1k %u ppo", ppo) << 4096u << 44100u << ppo;
    }
}

void TestBandLevels::bandsAreIterates_data()
{
    addLayouts();
}

// One output band per band of iterate(), with its edges and bin count.
// Exact: the edges are iterate()'s own floats, passed through.
void TestBandLevels::bandsAreIterates()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto source = makeSource(fftSize, sampleRate);
    const auto expected = Helper(source).bands(ppo);

    std::vector<Band> bands;
    Analysis::bandLevels(source, ppo, BandQuantity::Magnitude, bands);
    QCOMPARE(bands.size(), expected.size());
    for (size_t k = 0; k < bands.size(); ++k) {
        QCOMPARE(bands[k].start, expected[k].start);
        QCOMPARE(bands[k].end, expected[k].end);
        QCOMPARE(bands[k].centre, (expected[k].start + expected[k].end) / 2.f);
        QCOMPARE(bands[k].count, static_cast<unsigned int>(expected[k].bins.size()));
    }
}

void TestBandLevels::bandValueIsMeanOfItsBins_data()
{
    QTest::addColumn<int>("quantity");
    QTest::addColumn<bool>("invert");
    QTest::addColumn<unsigned int>("ppo");
    const std::vector<std::pair<const char *, BandQuantity>> quantities = {
        {"Magnitude", BandQuantity::Magnitude},
        {"MagnitudeLinear", BandQuantity::MagnitudeLinear},
        {"Phase", BandQuantity::Phase},
        {"Coherence", BandQuantity::Coherence},
        {"CoherenceSquared", BandQuantity::CoherenceSquared},
        {"CoherenceSnr", BandQuantity::CoherenceSnr},
        {"Level", BandQuantity::Level},
    };
    for (const auto &[name, quantity] : quantities) {
        for (unsigned int ppo : {0u, 6u, 24u}) {
            QTest::addRow("%s %u ppo", name, ppo) << static_cast<int>(quantity) << false << ppo;
        }
    }
    QTest::addRow("Magnitude inverted") << static_cast<int>(BandQuantity::Magnitude) << true << 12u;
    QTest::addRow("MagnitudeLinear inverted") << static_cast<int>(BandQuantity::MagnitudeLinear) << true << 12u;
}

// Each band's value is OSM's per-bin expression, summed over exactly that
// band's bins in bin order and divided by the count (the RTA level: 10 log10
// of the mean power, #134). The reference below is written out
// independently, with the same float operations in the same order, so the
// comparison is exact.
void TestBandLevels::bandValueIsMeanOfItsBins()
{
    QFETCH(int, quantity);
    QFETCH(bool, invert);
    QFETCH(unsigned int, ppo);
    const auto q = static_cast<BandQuantity>(quantity);
    auto source = makeSource(16384, 48000, 7);
    const auto expected = Helper(source).bands(ppo);

    std::vector<Band> bands;
    Analysis::BandOptions options;
    options.invert = invert;
    Analysis::bandLevels(source, ppo, q, bands, options);
    QCOMPARE(bands.size(), expected.size());

    for (size_t k = 0; k < bands.size(); ++k) {
        float value = 0, coherence = 0, peak = 0;
        Complex phase;
        for (auto i : expected[k].bins) {
            coherence += source->coherence(i);
            switch (q) {
            case BandQuantity::Magnitude:
                value += (invert ? -1 : 1) * source->magnitude(i);
                break;
            case BandQuantity::MagnitudeLinear:
                value += std::abs(std::pow(source->magnitudeRaw(i), invert ? -1 : 1));
                break;
            case BandQuantity::Phase:
                phase += source->phase(i);
                break;
            case BandQuantity::Coherence:
                value += source->coherence(i);
                break;
            case BandQuantity::CoherenceSquared:
                value += powf(source->coherence(i), 2);
                break;
            case BandQuantity::CoherenceSnr: {
                auto squared = powf(source->coherence(i), 2);
                value += 10.f * log10f(squared / (1 - squared));
                break;
            }
            case BandQuantity::Level:
                value += source->module(i) * source->module(i);
                peak = std::max(peak, source->peakSquared(i));
                break;
            case BandQuantity::GroupDelay:
                QFAIL("not in this test");
            }
        }
        const auto count = static_cast<unsigned int>(expected[k].bins.size());
        QCOMPARE(bands[k].coherence, coherence / count);
        switch (q) {
        case BandQuantity::Phase:
            QCOMPARE(bands[k].phase, phase / count);
            QCOMPARE(bands[k].value, (phase / count).arg());
            break;
        case BandQuantity::Level:
            QCOMPARE(bands[k].value, 10 * log10f(value / count));
            QCOMPARE(bands[k].peak, 10 * log10f(peak));
            break;
        default:
            QCOMPARE(bands[k].value, value / count);
        }
    }
}

void TestBandLevels::flatSpectrumReadsTheSameAtEverySmoothing_data()
{
    addLayouts();
}

// #134: a flat spectrum reads the same level in every band, whatever the
// band width. module = 0.5 makes every partial sum of module^2 = 0.25 exact
// in float (a multiple of 2^-2 below 2^22), and the division by the count
// exact, so every band must read 10 log10f(0.25) exactly. Before #134 the
// level rose by 10 log10(bins in the band).
void TestBandLevels::flatSpectrumReadsTheSameAtEverySmoothing()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto fake = std::make_shared<FakeSource>(fftSize, sampleRate, 1);
    std::vector<Abstract::Data::FTData> data(fftSize / 2);
    for (unsigned int i = 0; i < data.size(); ++i) {
        data[i].frequency = fake->frequency(i);
        data[i].module = 0.5f;
        data[i].peakSquared = 0.25f;
    }
    fake->setFrequencyDomainData(std::move(data));

    std::vector<Band> bands;
    Analysis::bandLevels(Shared::Source(fake), ppo, BandQuantity::Level, bands);
    QVERIFY(!bands.empty());
    for (const auto &band : bands) {
        QCOMPARE(band.value, 10 * log10f(0.25f));
        QCOMPARE(band.peak, 10 * log10f(0.25f));
    }
}

// Every bin at the same angle: each band reads that angle. The sums of
// equal float vectors round their real and imaginary parts separately, by a
// relative 2^-24 per addition: up to n * 2^-24 = 1.2e-4 for the widest band
// here (n < 2048), which turns the angle by at most half that difference of
// relative errors times 2, about 1.2e-4 rad. Tolerance 2e-4 rad (0.011°).
void TestBandLevels::constantPhaseReadsItsAngle()
{
    for (float angle : {-2.5f, -0.7f, 0.f, 1.3f, 3.f}) {
        auto fake = std::make_shared<FakeSource>(16384, 48000, 1);
        std::vector<Abstract::Data::FTData> data(8192);
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = fake->frequency(i);
            data[i].phase.polar(angle);
        }
        fake->setFrequencyDomainData(std::move(data));
        for (unsigned int ppo : {0u, 3u, 24u}) {
            std::vector<Band> bands;
            Analysis::bandLevels(Shared::Source(fake), ppo, BandQuantity::Phase, bands);
            QVERIFY(!bands.empty());
            for (const auto &band : bands) {
                QVERIFY2(std::abs(band.value - angle) < 2e-4f,
                         qPrintable(QString("angle %1, ppo %2, band at %3 Hz reads %4")
                                    .arg(angle).arg(ppo).arg(band.centre).arg(band.value)));
            }
        }
    }
}

void TestBandLevels::groupDelayIsOsmExpression_data()
{
    addLayouts();
}

// GroupDelay is OSM's GroupDelaySeriesRenderer::renderSeries() (tests-ci,
// src/chart/opengl/groupdelayseriesrenderer.cpp): its accumulate and
// beforeSpline lambdas, copied below in their own form, then the plot's
// axis scale 500 / pi (ms) and the sign the renderer drew with. The random
// phases (uniform in +-3.1 rad) wrap between most bins, so the unwrapping
// is exercised. The same float operations in the same order: exact.
void TestBandLevels::groupDelayIsOsmExpression()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto source = makeSource(fftSize, sampleRate, 11);
    const auto expected = Helper(source).bands(ppo);

    std::vector<Band> bands;
    Analysis::bandLevels(source, ppo, BandQuantity::GroupDelay, bands);
    QCOMPARE(bands.size(), expected.size());

    float value(0), lastValue(0), lastSegmentValue(0);
    float f1 = 0, f2 = 0;
    int periods = 0;
    for (size_t k = 0; k < bands.size(); ++k) {
        for (auto i : expected[k].bins) {
            auto v = source->phase(i).arg() + periods * 2.0 * M_PI;
            if (std::abs(lastValue - v) > M_PI) {
                periods += (lastValue - v) > 0 ? 1 : -1;
                v = source->phase(i).arg() + periods * 2.0 * M_PI;
            }
            value +=  v;
            lastValue = v;
            f2 = source->frequency(i);
        }
        const auto count = static_cast<unsigned int>(expected[k].bins.size());
        float v = value / count - lastSegmentValue;
        lastSegmentValue = value / count;
        v /= (f2 - f1);
        f1 = f2;
        value = 0;

        QCOMPARE(bands[k].value, -v * (500.f / static_cast<float>(M_PI)));
    }
}

void TestBandLevels::pureDelayReadsAsItsGroupDelay_data()
{
    QTest::addColumn<unsigned int>("ppo");
    for (unsigned int ppo : {0u, 3u, 12u, 48u}) {
        QTest::addRow("%u ppo", ppo) << ppo;
    }
}

// A pure 1 ms delay has a group delay of 1 ms at every frequency. The first
// band is firstGroupDelayBandReadsItsGroupDelay's (U15), so this test starts
// at the second.
//
// Tolerance 0.01 ms (1 %), for float rounding: the unwrapped phase reaches
// 2 pi f tau = 151 rad at 24 kHz, where a float step is 1.5e-5 rad; a
// band-to-band difference carries at most about 8 such steps (two args, two
// sums) = 1.2e-4 rad, over at least one bin, 2.93 Hz: 1.2e-4 / 2.93 * 500 / pi
// = 0.0065 ms.
//
// U14: with smoothing on, OSM divides the change of the band means of the
// phase by the change of the bands' LAST bin frequencies, but the mean phase
// follows the band's MEAN frequency. With smoothing off every band is one
// bin and the two steps are equal. With it on, for 16384 bins at 48 kHz:
// * in wide bands (many bins), the mean frequency moves by (1 + 1/r) / 2 of
//   the last-bin step, for the band ratio r = 2^(1/ppo), so a 1 ms delay
//   reads 0.897 ms at 1/3 octave and 0.972 ms at 1/12;
// * where a band holds one or a few bins (low frequencies, and more of the
//   range at fine smoothing) the two steps differ by whole bins, and the
//   same delay reads anywhere from 0.75 to 1.5 ms between 20 Hz and 20 kHz.
void TestBandLevels::pureDelayReadsAsItsGroupDelay()
{
    QFETCH(unsigned int, ppo);
    auto source = makeSource(16384, 48000, 1, 1.0);
    std::vector<Band> bands;
    Analysis::bandLevels(source, ppo, BandQuantity::GroupDelay, bands);
    QVERIFY(bands.size() > 2);

    // the band furthest from 1 ms; NaN counts as furthest
    float worst = bands[1].value, worstAt = bands[1].centre;
    for (auto band = bands.cbegin() + 1; band != bands.cend(); ++band) {
        if (std::isnan(worst)) {
            break;
        }
        if (std::isnan(band->value) || std::abs(band->value - 1.f) > std::abs(worst - 1.f)) {
            worst = band->value;
            worstAt = band->centre;
        }
    }
    qInfo("ppo %u: furthest from 1 ms: %.4f ms at %.1f Hz", ppo, double(worst), double(worstAt));
    if (ppo > 0) {
        OSM_EXPECT_FAIL_UNTRACKED("", "U14");
    }
    QVERIFY2(std::abs(worst - 1.f) <= 0.01f,
             qPrintable(QString("%1 ms at %2 Hz").arg(worst).arg(worstAt)));
}

void TestBandLevels::firstGroupDelayBandReadsItsGroupDelay_data()
{
    QTest::addColumn<double>("delay");
    QTest::addColumn<double>("offset");
    QTest::addRow("1 ms, polarity inverted") << 1.0 << M_PI;
    QTest::addRow("100 ms") << 100.0 << 0.0;
}

// The first band has no band below it to take a difference from, and reads
// its mean unwrapped phase over its last frequency (U15): the phase delay,
// not the group delay, and only modulo 2 pi, since the unwrapping starts at
// 0 rad. A constant phase offset (an inverted polarity) or a delay of more
// than half a period at the first band (43 ms at 11.7 Hz) moves it far from
// the delay: for a pure delay plus pi it reads -41.7 ms, and for 100 ms
// it reads 14.7 ms. The plot uses the first band only as the first spline
// control point, which pulls the curve's first drawn value (at the second
// band) by a sixth of the error.
//
// Smoothing off (one bin per band), so that U14 does not add to it: the
// second band must then read the delay, as the first should. Tolerance
// 0.01 ms, the float bound of pureDelayReadsAsItsGroupDelay (the phases
// here are smaller: at most 9.3 rad before wrapping, against 151 rad).
void TestBandLevels::firstGroupDelayBandReadsItsGroupDelay()
{
    QFETCH(double, delay);
    QFETCH(double, offset);
    auto source = makeSource(16384, 48000, 1, delay, offset);
    std::vector<Band> bands;
    Analysis::bandLevels(source, 0, BandQuantity::GroupDelay, bands);
    QVERIFY(bands.size() > 2);

    const auto tolerance = 0.01;
    QVERIFY2(std::abs(bands[1].value - delay) <= tolerance,
             qPrintable(QString("second band: %1 ms").arg(bands[1].value)));
    qInfo("first band at %.2f Hz: %.4f ms", double(bands[0].centre), double(bands[0].value));
    OSM_EXPECT_FAIL_UNTRACKED("", "U15");
    QVERIFY2(std::abs(bands[0].value - delay) <= tolerance,
             qPrintable(QString("first band: %1 ms").arg(bands[0].value)));
}

// The charts call bandLevels() on the render thread for every trace in
// every frame (ARCHITECTURE §5: no allocation per frame after the first).
// Once `bands` has grown, a call must not touch the heap, for every
// quantity and smoothing.
void TestBandLevels::noAllocationAfterWarmUp()
{
    auto source = makeSource(16384, 48000, 3);
    std::vector<Band> bands;
    for (int quantity = 0; quantity <= static_cast<int>(BandQuantity::Level); ++quantity) {
        for (unsigned int ppo : {0u, 12u}) {
            const auto q = static_cast<BandQuantity>(quantity);
            Analysis::bandLevels(source, ppo, q, bands);   // warm-up
            g_allocations = 0;
            g_counting = true;
            Analysis::bandLevels(source, ppo, q, bands);
            g_counting = false;
            QVERIFY2(g_allocations == 0,
                     qPrintable(QString("quantity %1, ppo %2: %3 allocation(s)")
                                .arg(quantity).arg(ppo).arg(g_allocations.load())));
        }
    }
}

QTEST_GUILESS_MAIN(TestBandLevels)
#include "tst_bandlevels.moc"
