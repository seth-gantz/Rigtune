/**
 *  Points-per-octave banding, Chart::FrequencyBasedSeriesHelper::iterate()
 *  (src/chart/frequencybasedserieshelper.cpp), which every spectrum, RTA and
 *  spectrogram renderer uses to group FFT bins into fractional-octave bands.
 *
 *  Scope (#134): the reported bug is that the RTA/spectrum renderers SUM the
 *  bin powers of a band where an average is expected. That arithmetic lives
 *  in the OpenGL/Metal renderers (rtaseriesrenderer.cpp renderPPOLine /
 *  renderBars, rtaseriesnode.mm, spectrogram renderers) and cannot run
 *  without a GPU context, so it is not tested here; see tests/README.md for
 *  the refactor that would make it testable. What is tested is the banding
 *  those renderers rely on: which bins land in which band, the band edges,
 *  and the per-band bin count they would need to divide by.
 *
 *  Input: a fake source with FFT bins at i * fs / N. Band grid: edges at
 *  11.71875 Hz * 2^(m / ppo). OSM builds the edges by repeated float
 *  multiplication, so they drift from the exact grid by up to m * 2^-24
 *  relative (< 4e-5 for the 11 octaves used); comparisons with the exact grid
 *  allow 1e-4 relative, which is still far below the 1.5% spacing of 48 ppo
 *  bands.
 */
#include <cmath>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "chart/frequencybasedserieshelper.h"

namespace {

constexpr double kStart = 24000.0 / 2048.0;     // 11.71875 Hz
constexpr double kEdgeTol = 1e-4;

class FakeSource : public Abstract::Source
{
public:
    FakeSource(unsigned int fftSize, unsigned int sampleRate) : Abstract::Source(nullptr)
    {
        std::vector<FTData> data(fftSize / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = static_cast<float>(double(i) * sampleRate / fftSize);
            data[i].module = 1.f;
        }
        setFrequencyDomainData(std::move(data));
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

struct Band {
    float start, end;
    unsigned int count;
    std::vector<unsigned int> bins;
};

class Helper : public Chart::FrequencyBasedSeriesHelper
{
public:
    explicit Helper(Shared::Source source) : m_source(std::move(source)) {}

    std::vector<Band> bands(unsigned int ppo, std::vector<unsigned int> *accumulated = nullptr)
    {
        std::vector<Band> result;
        std::vector<unsigned int> pending;
        iterate(ppo, [&](const unsigned int &i) {
            pending.push_back(i);
            if (accumulated) {
                accumulated->push_back(i);
            }
        }, [&](const float &start, const float &end, const unsigned int &count) {
            result.push_back({start, end, count, pending});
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

//! Position of f on the band grid, in grid steps.
double gridStep(double f, unsigned int ppo)
{
    return std::log2(f / kStart) * ppo;
}

} // namespace

class TestPpoBands : public QObject
{
    Q_OBJECT

private slots:
    void bandsCoverEveryBinOnce_data();
    void bandsCoverEveryBinOnce();
    void bandsFollowGrid_data();
    void bandsFollowGrid();
    void countsMatchBins_data();
    void countsMatchBins();
    void offModeCentresEachBin();
};

static void addLayouts()
{
    QTest::addColumn<unsigned int>("fftSize");
    QTest::addColumn<unsigned int>("sampleRate");
    QTest::addColumn<unsigned int>("ppo");
    for (unsigned int ppo : {1u, 3u, 6u, 12u, 24u, 48u}) {
        QTest::addRow("FFT14 48k %u ppo", ppo) << 16384u << 48000u << ppo;
        QTest::addRow("FFT16 96k %u ppo", ppo) << 65536u << 96000u << ppo;
        QTest::addRow("FFT12 44.1k %u ppo", ppo) << 4096u << 44100u << ppo;
    }
}

void TestPpoBands::bandsCoverEveryBinOnce_data()
{
    addLayouts();
}

// Every bin from the first one at or above 11.72 Hz to the last is
// accumulated exactly once, in order, and assigned to exactly one band.
void TestPpoBands::bandsCoverEveryBinOnce()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto source = std::make_shared<FakeSource>(fftSize, sampleRate);
    Helper helper{Shared::Source(source)};
    std::vector<unsigned int> accumulated;
    const auto bands = helper.bands(ppo, &accumulated);

    unsigned int first = 1;
    while (source->frequency(first) < kStart) {
        ++first;
    }
    QCOMPARE(accumulated.size(), size_t(fftSize / 2 - first));
    for (size_t k = 0; k < accumulated.size(); ++k) {
        QCOMPARE(accumulated[k], static_cast<unsigned int>(first + k));
    }
    size_t inBands = 0;
    for (const auto &b : bands) {
        inBands += b.bins.size();
    }
    QCOMPARE(inBands, accumulated.size());
}

void TestPpoBands::bandsFollowGrid_data()
{
    addLayouts();
}

// Bands are contiguous (each starts where the previous one ended), start at
// 11.71875 Hz, end on the grid 11.71875 * 2^(m/ppo), and contain only bins
// inside their edges. A band spans more than one grid step only where the
// skipped steps hold no bin (low frequencies, where bins are sparser than
// bands): empty bands are merged into the next band, never dropped.
void TestPpoBands::bandsFollowGrid()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto source = std::make_shared<FakeSource>(fftSize, sampleRate);
    Helper helper{Shared::Source(source)};
    const auto bands = helper.bands(ppo);
    QVERIFY(!bands.empty());
    QCOMPARE(double(bands.front().start), kStart);

    double previousStep = 0;
    for (size_t k = 0; k < bands.size(); ++k) {
        const auto &b = bands[k];
        if (k > 0) {
            QCOMPARE(b.start, bands[k - 1].end);
        }
        const double step = gridStep(b.end, ppo);
        const double m = std::round(step);
        QVERIFY2(std::abs(step - m) <= kEdgeTol * ppo * 1.5,
                 qPrintable(QString("band %1 ends at %2 Hz, grid step %3").arg(k).arg(b.end).arg(step)));
        QVERIFY2(m >= previousStep + 1, qPrintable(QString("band %1 does not advance the grid").arg(k)));
        // all bins inside (start, end], allowing for edge drift
        for (unsigned int i : b.bins) {
            const double f = source->frequency(i);
            QVERIFY2(f >= b.start * (1 - kEdgeTol) && f <= b.end * (1 + kEdgeTol),
                     qPrintable(QString("bin %1 (%2 Hz) outside band %3 .. %4 Hz").arg(i).arg(f).arg(b.start).arg(b.end)));
        }
        // a multi-step band: every bin must lie in its last grid step
        if (m > previousStep + 1) {
            const double lastStepStart = kStart * std::pow(2.0, (m - 1) / ppo);
            for (unsigned int i : b.bins) {
                QVERIFY2(source->frequency(i) >= lastStepStart * (1 - kEdgeTol),
                         qPrintable(QString("band %1 merged non-empty grid steps").arg(k)));
            }
        }
        previousStep = m;
    }
    qInfo("%zu bands, last ends at %.1f Hz", bands.size(), double(bands.back().end));
}

void TestPpoBands::countsMatchBins_data()
{
    addLayouts();
}

// The count passed to `collected` is what a renderer must divide by to
// average a band (#134). It must equal the number of bins accumulated for
// that band, and never be 0.
void TestPpoBands::countsMatchBins()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);
    QFETCH(unsigned int, ppo);
    auto source = std::make_shared<FakeSource>(fftSize, sampleRate);
    Helper helper{Shared::Source(source)};
    for (const auto &b : helper.bands(ppo)) {
        QVERIFY(b.count > 0);
        QCOMPARE(size_t(b.count), b.bins.size());
    }
}

// With ppo "off" (0, offered by the RTA and spectrum plots) every bin is
// its own band and should be drawn at its own frequency. iterate() reports
// bin i's value with a band centred on bin i + 1 (it emits the previous bin
// when it reaches the next one, using the new bin's frequency), so the RTA
// bars are shifted up by one bin (2.9 Hz at FFT14/48 kHz, i.e. 15% at
// 20 Hz), and the last band ends at +inf. Untracked U10.
void TestPpoBands::offModeCentresEachBin()
{
    auto source = std::make_shared<FakeSource>(16384, 48000);
    Helper helper{Shared::Source(source)};
    const auto bands = helper.bands(0);
    QCOMPARE(bands.size(), size_t(8192 - 4));
    QString firstMismatch;
    for (const auto &b : bands) {
        QCOMPARE(b.count, 1u);
        const double centre = (double(b.start) + double(b.end)) / 2;
        const double f = source->frequency(b.bins.front());
        if (!(std::abs(centre - f) <= 1e-3) && firstMismatch.isEmpty()) {
            firstMismatch = QString("bin %1 (%2 Hz) drawn at %3 Hz").arg(b.bins.front()).arg(f).arg(centre);
        }
    }
    qInfo("%s", qPrintable(firstMismatch.isEmpty() ? QString("all bins centred") : firstMismatch));
    OSM_EXPECT_FAIL_UNTRACKED("", "U10");
    QVERIFY2(firstMismatch.isEmpty(), qPrintable(firstMismatch));
}

QTEST_GUILESS_MAIN(TestPpoBands)
#include "tst_ppobands.moc"
