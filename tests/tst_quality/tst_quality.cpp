// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  Analysis::meanCoherence() and quality() (engine/analysis/quality.cpp):
 *  the Traces panel's quality badge and Setup's "clear peak" (DESIGN.md
 *  §5.6, D7). A display summary; no measurement value depends on it.
 *
 *  Input: a fake source with FFT bins at i * fs / N whose coherence is set
 *  per 1/3-octave band, using the bands bandLevels() itself reports
 *  (tst_bandlevels checks that banding against OSM's).
 */
#include <cmath>
#include <limits>
#include <vector>

#include <QtTest>

#include "abstract/source.h"
#include "analysis/bandlevels.h"
#include "analysis/quality.h"

namespace {

using Analysis::Band;
using Analysis::Quality;

class FakeSource : public Abstract::Source
{
public:
    FakeSource(unsigned int fftSize, unsigned int sampleRate) : Abstract::Source(nullptr)
    {
        std::vector<FTData> data(fftSize / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = static_cast<float>(double(i) * sampleRate / fftSize);
        }
        setFrequencyDomainData(std::move(data));
    }
    // Each bin takes value(band) of the band that holds it: bands hold the
    // bins above their start, up to and including their end
    // (FrequencyBasedSeriesHelper::iterate()). Bins outside every band
    // take `outside`.
    template<typename F> void setCoherence(const std::vector<Band> &bands, F value, float outside)
    {
        std::vector<FTData> data(frequencyDomainSize());
        for (unsigned int i = 0; i < data.size(); ++i) {
            data[i].frequency = frequency(i);
            data[i].coherence = outside;
            for (std::size_t k = 0; k < bands.size(); ++k) {
                if (data[i].frequency > bands[k].start && data[i].frequency <= bands[k].end) {
                    data[i].coherence = value(k);
                    break;
                }
            }
        }
        setFrequencyDomainData(std::move(data));
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

std::vector<Band> thirdOctaveBands(const Shared::Source &source)
{
    std::vector<Band> bands;
    Analysis::bandLevels(source, 3, Analysis::BandQuantity::Coherence, bands);
    return bands;
}

bool inRange(const Band &band)
{
    return band.centre >= Analysis::QUALITY_LOW_FREQUENCY && band.centre <= Analysis::QUALITY_HIGH_FREQUENCY;
}

} // namespace

class TestQuality : public QObject
{
    Q_OBJECT

private slots:
    void meanOfTheBandsFrom100HzTo10kHz_data();
    void meanOfTheBandsFrom100HzTo10kHz();
    void noDataReadsAsNone();
    void thresholds();
};

void TestQuality::meanOfTheBandsFrom100HzTo10kHz_data()
{
    QTest::addColumn<unsigned int>("fftSize");
    QTest::addColumn<unsigned int>("sampleRate");
    QTest::newRow("16384 at 48 kHz") << 16384u << 48000u;
    QTest::newRow("8192 at 44.1 kHz") << 8192u << 44100u;
    QTest::newRow("32768 at 96 kHz") << 32768u << 96000u;
}

// Each band from 100 Hz to 10 kHz gets its own coherence, 0.30 to 0.99;
// every other bin is 0. The result is the mean of those bands' values,
// so the bands outside the range, and the bins outside every band, count
// for nothing.
//
// Tolerance 1e-4: each band mean sums n equal floats, which rounds by at
// most n * 2^-24 relative; the widest band here (near 10 kHz at FFT 32768
// and 96 kHz) has about 800 bins, 4.8e-5. The mean over about 21 bands is
// taken in double. Any band too many or too few moves the mean by more
// than 0.005.
void TestQuality::meanOfTheBandsFrom100HzTo10kHz()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, sampleRate);

    auto fake = std::make_shared<FakeSource>(fftSize, sampleRate);
    const Shared::Source source(fake);
    const auto bands = thirdOctaveBands(source);
    auto value = [&bands](std::size_t k) {
        return inRange(bands[k]) ? 0.30f + 0.69f * static_cast<float>(k % 7) / 6.f : 0.f;
    };
    fake->setCoherence(bands, value, 0.f);

    double sum = 0;
    unsigned int count = 0;
    for (std::size_t k = 0; k < bands.size(); ++k) {
        if (inRange(bands[k])) {
            sum += value(k);
            ++count;
        }
    }
    QVERIFY2(count >= 20 && count <= 21, qPrintable(QString("%1 bands in range").arg(count)));

    std::vector<Band> scratch;
    const float mean = Analysis::meanCoherence(source, scratch);
    QVERIFY2(std::abs(mean - sum / count) <= 1e-4,
             qPrintable(QString("mean %1, expected %2").arg(mean).arg(sum / count)));

    // the same with every bin outside the range at full coherence
    auto outsideIsOne = [&](std::size_t k) {
        return inRange(bands[k]) ? value(k) : 1.f;
    };
    fake->setCoherence(bands, outsideIsOne, 1.f);
    QVERIFY(std::abs(Analysis::meanCoherence(source, scratch) - sum / count) <= 1e-4);
}

// A source without frequency data, and a null source, have no quality.
void TestQuality::noDataReadsAsNone()
{
    auto empty = std::make_shared<FakeSource>(0, 48000);
    std::vector<Band> scratch;
    QVERIFY(std::isnan(Analysis::meanCoherence(Shared::Source(empty), scratch)));
    QVERIFY(std::isnan(Analysis::meanCoherence(Shared::Source(), scratch)));
    QCOMPARE(Analysis::quality(std::numeric_limits<float>::quiet_NaN()), Quality::None);
}

// DESIGN.md §5.6: Good from 90 %, Fair from 70 %, Poor below. The
// boundaries belong to the better class.
void TestQuality::thresholds()
{
    QCOMPARE(Analysis::quality(1.f), Quality::Good);
    QCOMPARE(Analysis::quality(0.9f), Quality::Good);
    QCOMPARE(Analysis::quality(std::nextafter(0.9f, 0.f)), Quality::Fair);
    QCOMPARE(Analysis::quality(0.7f), Quality::Fair);
    QCOMPARE(Analysis::quality(std::nextafter(0.7f, 0.f)), Quality::Poor);
    QCOMPARE(Analysis::quality(0.f), Quality::Poor);
}

QTEST_GUILESS_MAIN(TestQuality)
#include "tst_quality.moc"
