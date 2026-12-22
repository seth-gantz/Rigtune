// SPDX-License-Identifier: GPL-3.0-or-later
//
// The geometry of the chart items (app/charts/chartgeometry.h and the
// plots' static build functions), without a window (PLAN.md §2.3):
// axis mapping, OSM's spline through the bands, triangle-strip widths and
// joins, phase wrap splitting, RTA bars, decimation, the spectrogram row,
// and no allocation once the buffers have grown.
//
// Tolerances: geometry is computed in float from pixel coordinates below
// 10^4, so positions carry rounding of about 10^-3 px at most; 10^-3 px is
// used where a distance is checked. Values that come from the same float
// expressions as OSM's are compared exactly.

#include <cmath>
#include <memory>
#include <random>
#include <vector>

#include <QtTest>

#include "abstract/source.h"
#include "allocationcounter.h"
#include "analysis/bands.h"
#include "analysis/levels.h"
#include "chartgeometry.h"
#include "charttrace.h"
#include "crosshairreadout.h"
#include "frequencyaxis.h"
#include "frequencyplotitem.h"
#include "inferno.h"
#include "spectrogramitem.h"
#include "timeplotitem.h"
#include "valueaxis.h"
#include "valuestablemodel.h"

// QCOMPARE compares floats fuzzily; values that must be OSM's bit for bit
// are compared with ==.
#define COMPARE_EXACTLY(actual, expected) \
    QVERIFY2((actual) == (expected), qPrintable(QStringLiteral("%1 is not %2") \
             .arg(double(actual), 0, 'g', 9).arg(double(expected), 0, 'g', 9)))

using namespace Charts;
using Analysis::Band;
using Analysis::BandQuantity;

namespace {

class FakeSource : public Abstract::Source
{
public:
    // Random values per bin; with delayMs, the phase of a pure delay.
    FakeSource(unsigned int fftSize, unsigned int sampleRate, unsigned int seed, double delayMs = 0)
        : Abstract::Source(nullptr)
    {
        std::mt19937 random(seed);
        std::uniform_real_distribution<float> gain(0.25f, 4.f), angle(-3.1f, 3.1f), unit(0.f, 1.f);
        std::vector<FTData> data(fftSize / 2);
        for (unsigned int i = 0; i < data.size(); ++i) {
            const double f = double(i) * sampleRate / fftSize;
            data[i].frequency = static_cast<float>(f);
            data[i].magnitude = gain(random);
            data[i].module = gain(random) * 0.01f;
            data[i].peakSquared = data[i].module * data[i].module * 2;
            data[i].coherence = 0.999f * unit(random);
            if (delayMs > 0) {
                data[i].phase.polar(static_cast<float>(-2 * M_PI * f * delayMs / 1000));
            } else {
                data[i].phase.polar(angle(random));
            }
        }
        setFrequencyDomainData(std::move(data));
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

Shared::Source makeSource(unsigned int fftSize, unsigned int sampleRate, unsigned int seed, double delayMs = 0)
{
    return Shared::Source(std::make_shared<FakeSource>(fftSize, sampleRate, seed, delayMs));
}

struct Segment {
    float f1, f2;
    float a[4];
    float c[4];
};

// MagnitudeSeriesRenderer's use of iterateForSpline (tests-ci,
// src/chart/opengl/magnitudeseriesrenderer.cpp), drawing removed: the
// segments OSM drew.
class OsmSpline : public Chart::FrequencyBasedSeriesHelper
{
public:
    explicit OsmSpline(Shared::Source source) : m_source(std::move(source)) {}

    std::vector<Segment> magnitude(unsigned int ppo)
    {
        std::vector<Segment> result;
        float value = 0.f, coherence = 0.f;
        auto accumulate = [this, &coherence, &value](const unsigned int &i) {
            coherence += m_source->coherence(i);
            value += m_source->magnitude(i);
        };
        auto collected = [&](const float &f1, const float &f2, const float *ac, const float *c) {
            Segment s{f1, f2, {ac[0], ac[1], ac[2], ac[3]}, {c[0], c[1], c[2], c[3]}};
            result.push_back(s);
            value = 0.f;
            coherence = 0.f;
        };
        iterateForSpline<float, float>(ppo, &value, &coherence, accumulate, collected);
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

std::vector<Segment> splineSegments(const std::vector<Band> &bands)
{
    std::vector<Segment> result;
    forEachSplineSegment<float>(bands, [](const Band &b) {
        return b.value;
    }, [&](float f1, float f2, const Spline<float> &v, const Spline<float> &c) {
        result.push_back({f1, f2, {v.a[0], v.a[1], v.a[2], v.a[3]}, {c.a[0], c.a[1], c.a[2], c.a[3]}});
    });
    return result;
}

std::vector<Band> bandsOf(const Shared::Source &source, unsigned int ppo, BandQuantity quantity)
{
    std::vector<Band> bands;
    Analysis::bandLevels(source, ppo, quantity, bands);
    return bands;
}

// distance from point p to the line through a and b
double distanceToLine(double px, double py, double ax, double ay, double bx, double by)
{
    const double dx = bx - ax, dy = by - ay;
    return std::abs(dy * px - dx * py + bx * ay - by * ax) / std::hypot(dx, dy);
}

double triangleArea(const Vertex &a, const Vertex &b, const Vertex &c)
{
    return std::abs((double(b.x) - a.x) * (double(c.y) - a.y) - (double(c.x) - a.x) * (double(b.y) - a.y)) / 2;
}

} // namespace

class TestChartGeometry : public QObject
{
    Q_OBJECT

private slots:
    void mapsRoundTrip();
    void frequencyAxisZoomKeepsTheFrequencyUnderThePointer();
    void frequencyAxisStaysInsideItsLimits();
    void ticksAreNice();
    void numbersUseTheMinusSign();

    void splineValuesAreOsms_data();
    void splineValuesAreOsms();
    void splineCoherenceIsOsmsAfterTheFirstFourSegments_data();
    void splineCoherenceIsOsmsAfterTheFirstFourSegments();
    void firstSegmentsFadeWithTheBandMeans();
    void fewerThanFourBandsDrawNothing();
    void segmentStepsFollowPixels();
    void coherenceAlphaIsOsmsAboveTheFloor();

    void straightStripHasItsWidth();
    void mitredJoinKeepsTheWidth();
    void sharpTurnGetsABevel();
    void runsAreJoinedByDegenerateTriangles();
    void decimationKeepsEachColumnsEnvelope();
    void premultipliedAlpha();

    void phaseWrapsSplitTheLine();
    void rtaBarsLeaveAPixelEachSide();
    void timeCurveDrawsOnlyWhatIsInView();
    void spectrogramRowMapsLevelsOntoInferno();
    void paddingDrawsNothing();

    void noAllocationAfterWarmUp();

    void readoutReadsAsTheValuesTable();
    void readoutInterpolatesBetweenBands();
    void readoutPeriodAndWavelength();

    void hoverReadsTheLineAsDrawn();
    void hoverFindsTheTraceUnderThePointer();
};

void TestChartGeometry::mapsRoundTrip()
{
    // relative 1e-12: double arithmetic on values below 1e5
    const LinearMap y(-18, 18, 300, 0);
    QCOMPARE(y(-18), 300.0);
    QCOMPARE(y(18), 0.0);
    QVERIFY(std::abs(y.inverse(y(7.5)) - 7.5) < 1e-12);
    const LogMap x(20, 20000, 0, 1000);
    QVERIFY(std::abs(x(20)) < 1e-9);
    QVERIFY(std::abs(x(20000) - 1000) < 1e-9);
    QVERIFY(std::abs(x(632.4555320336759) - 500) < 1e-9);     // the geometric mean is the middle
    QVERIFY(std::abs(x.inverse(x(1234.5)) / 1234.5 - 1) < 1e-12);
}

void TestChartGeometry::frequencyAxisZoomKeepsTheFrequencyUnderThePointer()
{
    // relative 1e-9: logs and exps in double
    FrequencyAxis axis;
    const double width = 800, px = 300;
    const double before = axis.toFrequency(px, width);
    axis.zoom(2, px, width);
    QVERIFY(std::abs(axis.toFrequency(px, width) / before - 1) < 1e-9);
    QVERIFY(std::abs(std::log(axis.max() / axis.min()) - std::log(1000.0) / 2) < 1e-9);
    axis.pan(100, width);
    QVERIFY(std::abs(axis.toFrequency(px + 100, width) / before - 1) < 1e-9);
    axis.reset();
    QCOMPARE(axis.min(), FrequencyAxis::DEFAULT_MIN);
    QCOMPARE(axis.max(), FrequencyAxis::DEFAULT_MAX);
}

void TestChartGeometry::frequencyAxisStaysInsideItsLimits()
{
    FrequencyAxis axis;
    axis.zoom(0.001, 400, 800);
    QCOMPARE(axis.min(), FrequencyAxis::LOWER_LIMIT);
    QCOMPARE(axis.max(), FrequencyAxis::UPPER_LIMIT);
    axis.reset();
    for (int i = 0; i < 100; ++i) {
        axis.zoom(4, 400, 800);
    }
    QVERIFY(axis.max() / axis.min() >= FrequencyAxis::MINIMUM_SPAN * (1 - 1e-9));
    axis.pan(-1e6, 800);
    QVERIFY(axis.max() <= FrequencyAxis::UPPER_LIMIT);

    ValueAxis value;
    value.setLowerLimit(-36);
    value.setUpperLimit(36);
    value.setRange(-18, 18);
    value.zoom(0.1, 0, 300);
    QCOMPARE(value.min(), -36.0);
    QCOMPARE(value.max(), 36.0);
}

void TestChartGeometry::ticksAreNice()
{
    QCOMPARE(niceStep(3.1), 5.0);
    QCOMPARE(niceStep(0.012), 0.02);
    QCOMPARE(niceStep(20), 20.0);
    QCOMPARE(niceStep(31, {15, 30, 45, 90, 180}), 45.0);
    std::vector<double> ticks;
    linearTicks(-18, 18, 5, ticks);
    QCOMPARE(ticks, (std::vector<double>{-15, -10, -5, 0, 5, 10, 15}));
    logTicks(20, 20000, 0, ticks);
    QCOMPARE(ticks.front(), 20.0);
    QCOMPARE(ticks.back(), 20000.0);
    QCOMPARE(ticks.size(), size_t(10));     // 20 50 100 200 500 1k 2k 5k 10k 20k
    logTicks(20, 20000, 1, ticks);
    QCOMPARE(ticks.size(), size_t(8 + 9 + 9 + 2));  // 20..90, 100..900, 1k..9k, 10k, 20k
}

void TestChartGeometry::numbersUseTheMinusSign()
{
    const QString minus(QChar(0x2212));
    QCOMPARE(formatNumber(-2.2, 1), minus + "2.2");
    QCOMPARE(formatNumber(-10, 0), minus + "10");
    QCOMPARE(formatNumber(3.14159, 2), QString("3.14"));
    // rounds to zero: no sign
    QCOMPARE(formatNumber(-0.04, 1), QString("0.0"));
    QCOMPARE(formatNumber(-0.4, 0), QString("0"));
    QCOMPARE(formatNumber(-0.0, 2), QString("0.00"));
    QCOMPARE(formatNumber(-0.06, 1), minus + "0.1");
}

void TestChartGeometry::splineValuesAreOsms_data()
{
    QTest::addColumn<unsigned int>("fftSize");
    QTest::addColumn<unsigned int>("ppo");
    for (unsigned int ppo : {0u, 3u, 12u, 48u}) {
        QTest::addRow("FFT14, %u ppo", ppo) << 16384u << ppo;
        QTest::addRow("FFT10, %u ppo", ppo) << 1024u << ppo;
    }
}

// The segments and their value coefficients are OSM's, exactly: the band
// values are iterateForSpline's (tst_bandlevels) and the coefficients use
// the same float expressions.
void TestChartGeometry::splineValuesAreOsms()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, ppo);
    const auto source = makeSource(fftSize, 48000, 5);
    const auto expected = OsmSpline(source).magnitude(ppo);
    const auto actual = splineSegments(bandsOf(source, ppo, BandQuantity::Magnitude));
    QCOMPARE(actual.size(), expected.size());
    QVERIFY(!actual.empty());
    for (size_t k = 0; k < actual.size(); ++k) {
        COMPARE_EXACTLY(actual[k].f1, expected[k].f1);
        COMPARE_EXACTLY(actual[k].f2, expected[k].f2);
        for (int j = 0; j < 4; ++j) {
            COMPARE_EXACTLY(actual[k].a[j], expected[k].a[j]);
        }
    }
}

void TestChartGeometry::splineCoherenceIsOsmsAfterTheFirstFourSegments_data()
{
    splineValuesAreOsms_data();
}

// The coherence spline, which the fade reads, is OSM's from the fifth
// segment on; the first four are U18 (firstSegmentsFadeWithTheBandMeans).
void TestChartGeometry::splineCoherenceIsOsmsAfterTheFirstFourSegments()
{
    QFETCH(unsigned int, fftSize);
    QFETCH(unsigned int, ppo);
    const auto source = makeSource(fftSize, 48000, 6);
    const auto expected = OsmSpline(source).magnitude(ppo);
    const auto actual = splineSegments(bandsOf(source, ppo, BandQuantity::Magnitude));
    QCOMPARE(actual.size(), expected.size());
    for (size_t k = 4; k < actual.size(); ++k) {
        for (int j = 0; j < 4; ++j) {
            COMPARE_EXACTLY(actual[k].c[j], expected[k].c[j]);
        }
    }
}

// tests/README.md U18. OSM's renderers reset the coherence sum only once a
// segment is drawn, which first happens at band 3: bands 1, 2 and 3 each
// carried the previous bands' running mean into theirs, so the fade of the
// first four segments (bands 0-3 to 3-6) read that instead of each band's
// coherence. The charts use each band's mean (Analysis::bandLevels()). This
// shows the difference, which only the fade of the lowest four segments
// sees; the values drawn are the same (splineValuesAreOsms).
void TestChartGeometry::firstSegmentsFadeWithTheBandMeans()
{
    const auto source = makeSource(16384, 48000, 7);
    const auto bands = bandsOf(source, 12, BandQuantity::Magnitude);
    const auto expected = OsmSpline(source).magnitude(12);
    const auto actual = splineSegments(bands);

    // ours: the spline through the band means
    const float p[4] = {bands[0].coherence, bands[1].coherence, bands[2].coherence, bands[3].coherence};
    const auto s = splineThrough(p);
    for (int j = 0; j < 4; ++j) {
        COMPARE_EXACTLY(actual[0].c[j], s.a[j]);
    }
    // OSM's differs there, and up to the fourth segment
    for (size_t k = 0; k < 4; ++k) {
        bool differs = false;
        for (int j = 0; j < 4; ++j) {
            differs = differs || actual[k].c[j] != expected[k].c[j];
        }
        QVERIFY2(differs, qPrintable(QString("segment %1").arg(k)));
    }
}

void TestChartGeometry::fewerThanFourBandsDrawNothing()
{
    std::vector<Band> bands(3);
    QVERIFY(splineSegments(bands).empty());
    bands.resize(4);
    for (size_t k = 0; k < bands.size(); ++k) {
        bands[k].centre = float(100 * (k + 1));
    }
    const auto segments = splineSegments(bands);
    // bands 1 to 2, then 2 to 3 with the phantom point (OSM's end)
    QCOMPARE(segments.size(), size_t(2));
    QCOMPARE(segments[0].f1, 200.f);
    QCOMPARE(segments[1].f2, 400.f);
}

void TestChartGeometry::segmentStepsFollowPixels()
{
    QCOMPARE(segmentSteps(0.2), 1);
    QCOMPARE(segmentSteps(1), 1);
    QCOMPARE(segmentSteps(1.5), 2);
    QCOMPARE(segmentSteps(9), 9);
    QCOMPARE(segmentSteps(300), 16);
}

// The old fragment shader (shaders/magnitude.frag), in float, with the
// floor at 0: exact.
void TestChartGeometry::coherenceAlphaIsOsmsAboveTheFloor()
{
    const float threshold = 0.7f;
    for (float c = 0; c <= 1.05f; c += 0.01f) {
        float expected = 1.f;
        if (c < 1.f) {
            if (c < threshold) {
                expected = 0;
            } else {
                const float k = 1.f / (1.f - threshold);
                const float b = -k * threshold;
                expected = std::sqrt(k * c + b);
            }
        }
        COMPARE_EXACTLY(coherenceAlpha(c, threshold, 0.f), expected);
        COMPARE_EXACTLY(coherenceAlpha(c, threshold, 0.2f), std::max(expected, 0.2f));
    }
}

void TestChartGeometry::straightStripHasItsWidth()
{
    StripBuilder strip;
    strip.reset(3, Qt::red);
    strip.addPoint(10, 50);
    strip.addPoint(100, 50);
    strip.addPoint(200, 50);
    const auto &v = strip.finish();
    QCOMPARE(v.size(), size_t(6));
    for (size_t i = 0; i < v.size(); i += 2) {
        QCOMPARE(v[i].y - v[i + 1].y, 3.f);
        QCOMPARE(v[i].x, v[i + 1].x);
    }
    // a diagonal: the two edges are 3 px apart
    strip.reset(3, Qt::red);
    strip.addPoint(0, 0);
    strip.addPoint(300, 400);
    const auto &d = strip.finish();
    QVERIFY(std::abs(distanceToLine(d[1].x, d[1].y, d[0].x, d[0].y, d[2].x, d[2].y) - 3) < 1e-3);
}

void TestChartGeometry::mitredJoinKeepsTheWidth()
{
    // a right angle: the mitre corner is half the width from both segments
    StripBuilder strip;
    strip.reset(4, Qt::red);
    strip.addPoint(0, 100);
    strip.addPoint(100, 100);
    strip.addPoint(100, 0);
    const auto &v = strip.finish();
    QCOMPARE(v.size(), size_t(6));
    for (int side : {2, 3}) {
        QVERIFY(std::abs(distanceToLine(v[side].x, v[side].y, 0, 100, 100, 100) - 2) < 1e-3);
        QVERIFY(std::abs(distanceToLine(v[side].x, v[side].y, 100, 100, 100, 0) - 2) < 1e-3);
    }
}

void TestChartGeometry::sharpTurnGetsABevel()
{
    // up 100 px and straight back down one pixel along: a 179 degree turn
    StripBuilder strip;
    strip.reset(2, Qt::red);
    strip.addPoint(0, 100);
    strip.addPoint(1, 0);
    strip.addPoint(2, 100);
    const auto &v = strip.finish();
    QCOMPARE(v.size(), size_t(8));      // 2 + 4 at the tip + 2
    // no vertex is further than the half width from the tip
    for (size_t i = 2; i < 6; ++i) {
        QVERIFY(std::hypot(v[i].x - 1.0, v[i].y - 0.0) < 1 + 1e-3);
    }
}

void TestChartGeometry::runsAreJoinedByDegenerateTriangles()
{
    StripBuilder strip;
    strip.reset(2, Qt::red);
    strip.addPoint(0, 0);
    strip.addPoint(10, 0);
    strip.breakLine();
    strip.addPoint(20, 10);
    strip.addPoint(30, 10);
    strip.addPoint(std::nanf(""), 0);   // NaN ends a run too
    strip.addPoint(40, 20);
    strip.addPoint(50, 20);
    const auto &v = strip.finish();
    // 4 vertices per run, and 2 more at each join: the last vertex of the
    // run before, and the first of the run after, repeated
    QCOMPARE(v.size(), size_t(3 * 4 + 2 * 2));
    // the four triangles around each join have two equal corners: no area
    // (exactly, as the corners are copies)
    for (size_t i : {3, 4, 5, 6, 9, 10, 11, 12}) {
        QCOMPARE(triangleArea(v[i - 1], v[i], v[i + 1]), 0.0);
    }
    // and the runs themselves draw
    for (size_t i : {1, 2, 7, 8, 13, 14}) {
        QVERIFY(triangleArea(v[i - 1], v[i], v[i + 1]) > 1);
    }
    // a lone point has no direction: nothing drawn for it
    strip.reset(2, Qt::red);
    strip.addPoint(5, 5);
    QVERIFY(strip.finish().empty());
}

void TestChartGeometry::decimationKeepsEachColumnsEnvelope()
{
    StripBuilder strip;
    strip.reset(2, Qt::red, true);
    std::mt19937 random(3);
    std::uniform_real_distribution<float> value(0, 100);
    std::vector<float> lo(10, 1e9f), hi(10, -1e9f);
    for (int i = 0; i < 1000; ++i) {
        const float x = i / 100.f;      // 100 points per pixel column
        const float y = value(random);
        strip.addPoint(x, y);
        auto c = static_cast<size_t>(x);
        lo[c] = std::min(lo[c], y);
        hi[c] = std::max(hi[c], y);
    }
    strip.finish();
    const auto &points = strip.points();
    QVERIFY(points.size() <= 40);
    std::vector<float> plo(10, 1e9f), phi(10, -1e9f);
    for (const auto &p : points) {
        auto c = static_cast<size_t>(p.x);
        plo[c] = std::min(plo[c], p.y);
        phi[c] = std::max(phi[c], p.y);
    }
    QCOMPARE(plo, lo);
    QCOMPARE(phi, hi);
    // and keeps their order along x
    for (size_t i = 1; i < points.size(); ++i) {
        QVERIFY(points[i].x >= points[i - 1].x);
    }
}

void TestChartGeometry::premultipliedAlpha()
{
    StripBuilder strip;
    strip.reset(2, QColor(200, 100, 50));
    strip.addPoint(0, 0, 0.5f);
    strip.addPoint(10, 0, 0.5f);
    const auto &v = strip.finish();
    QCOMPARE(int(v[0].a), 128);
    QCOMPARE(int(v[0].r), 100);
    QCOMPARE(int(v[0].g), 50);
    QCOMPARE(int(v[0].b), 25);
}

// A pure delay winds the phase through +-180 degrees: the line breaks at
// each wrap, runs past the edge on both sides, and no piece of it crosses
// the plot.
//
// 0.25 ms turns the phase once every 4 kHz, so that 1/24 octave bands
// (586 Hz apart at 20 kHz) sample each turn several times.
void TestChartGeometry::phaseWrapsSplitTheLine()
{
    const auto source = makeSource(16384, 48000, 1, 0.25);
    const auto bands = bandsOf(source, 24, BandQuantity::Phase);
    FrequencyPlotItem::Settings settings;
    settings.type = FrequencyPlotItem::Phase;
    settings.pointsPerOctave = 24;
    settings.coherenceFade = false;
    const double w = 1000, h = 400;
    StripBuilder strip;
    QuadBuilder quads;
    FrequencyPlotItem::build(settings, bands, LogMap(20, 20000, 0, w), LinearMap(-180, 180, h, 0),
                             w, h, 2, Qt::red, strip, quads);
    const auto &points = strip.points();
    int runs = 0;
    for (size_t i = 0; i < points.size(); ++i) {
        if (points[i].start) {
            ++runs;
            // a run that starts after a wrap starts outside the plot
            if (i > 0) {
                QVERIFY(points[i].y < 0 || points[i].y > h);
                QVERIFY(points[i - 1].y < 0 || points[i - 1].y > h);
            }
            continue;
        }
        QVERIFY2(std::abs(points[i].y - points[i - 1].y) < h / 2,
                 qPrintable(QString("a jump of %1 px at %2 px").arg(points[i].y - points[i - 1].y).arg(points[i].x)));
    }
    // -90 degrees per kHz wraps at 2, 6, 10, 14 and 18 kHz: six runs
    QCOMPARE(runs, 6);
}

void TestChartGeometry::rtaBarsLeaveAPixelEachSide()
{
    std::vector<Band> bands;
    for (int k = 0; k < 10; ++k) {
        Band b;
        b.start = 100.f * std::pow(2.f, k / 3.f);
        b.end = 100.f * std::pow(2.f, (k + 1) / 3.f);
        b.centre = (b.start + b.end) / 2;
        b.value = -20;
        b.peak = -10;
        bands.push_back(b);
    }
    FrequencyPlotItem::Settings settings;
    settings.type = FrequencyPlotItem::Rta;
    settings.rtaStyle = FrequencyPlotItem::RtaBars;
    settings.showPeaks = true;
    const double w = 1000, h = 300;
    const LogMap x(100, 1000, 0, w);
    StripBuilder strip;
    QuadBuilder quads;
    FrequencyPlotItem::build(settings, bands, x, LinearMap(-140, 0, h, 0), w, h, 2, Qt::red, strip, quads);
    const auto &v = quads.vertices();
    // bands 0..9 end at 100 * 2^(10/3) = 1008 Hz, all in view: a bar and a
    // peak each
    QCOMPARE(v.size(), size_t(10 * 2 * 6));
    for (size_t k = 0; k < 10; ++k) {
        const auto &bar = v[k * 12];
        QVERIFY(std::abs(bar.x - (x(bands[k].start) + 1)) < 1e-3);
        QVERIFY(std::abs(v[k * 12 + 5].x - (x(bands[k].end) - 1)) < 1e-3);
        QVERIFY(std::abs(v[k * 12 + 5].y - h) < 1e-3);  // down to the bottom
    }
}

void TestChartGeometry::timeCurveDrawsOnlyWhatIsInView()
{
    std::vector<Analysis::TimePoint> points;
    for (int i = -8192; i < 8192; ++i) {
        points.push_back({i / 48.f, std::sin(i / 10.f)});
    }
    StripBuilder strip;
    const double w = 1000;
    TimePlotItem::buildCurve(points, LinearMap(-5, 5, 0, w), LinearMap(-1, 1, 200, 0), w, 2, Qt::red, strip);
    const auto &drawn = strip.points();
    // the view and a margin of the line width + 2 px (0.04 ms) on each
    // side: -5.04 to 5.04 ms holds samples -241 to 241 at 48 per ms, and
    // one more is drawn on each side
    QCOMPARE(drawn.size(), size_t(2 * 242 + 1));
    QVERIFY(drawn.front().x < -4);
    QVERIFY(drawn.back().x > w + 4);
}

void TestChartGeometry::spectrogramRowMapsLevelsOntoInferno()
{
    std::vector<Band> bands;
    for (int k = 0; k < 4; ++k) {
        Band b;
        b.centre = 100.f * std::pow(10.f, static_cast<float>(k));   // 100 Hz .. 100 kHz
        b.value = k < 2 ? -90.f : 10.f;
        bands.push_back(b);
    }
    std::vector<uchar> row(4 * 100);
    spectrogramRow(bands, 10, 1e6, -90, 10, row.data(), 100);
    auto pixel = [&row](int c) {
        return qRgba(row[4 * c], row[4 * c + 1], row[4 * c + 2], row[4 * c + 3]);
    };
    // 10 Hz .. 1 MHz over 100 columns: 20 per decade
    QCOMPARE(qAlpha(pixel(5)), 0);              // 18 Hz: below the first band
    QCOMPARE(pixel(25), infernoColor(0));       // 178 Hz: between two -90 dB bands
    QCOMPARE(pixel(65), infernoColor(1));       // 18 kHz: between two +10 dB bands
    QCOMPARE(qAlpha(pixel(95)), 0);             // 562 kHz: above the last band
    // 3.35 kHz, 52.5 % of the way from 1 to 10 kHz in log frequency:
    // -37.5 dB, 52.5 % of the way from -90 to +10 dB
    QCOMPARE(pixel(50), infernoColor(0.525f));
    QCOMPARE(infernoColor(1), qRgba(qRound(INFERNO[255][0] * 255), qRound(INFERNO[255][1] * 255),
                                    qRound(INFERNO[255][2] * 255), 255));
}

void TestChartGeometry::paddingDrawsNothing()
{
    std::vector<Vertex> source = {{1, 2, 3, 4, 5, 6}, {7, 8, 9, 10, 11, 12}};
    std::vector<Vertex> target(5);
    copyPadded(source, target.data(), target.size());
    QCOMPARE(target[0].x, 1.f);
    for (size_t i = 1; i < target.size(); ++i) {
        QCOMPARE(target[i].x, 7.f);
        QCOMPARE(target[i].y, 8.f);
        QCOMPARE(int(target[i].a), 12);
    }
    QCOMPARE(grownCapacity(0, 10), size_t(10));
    QCOMPARE(grownCapacity(100, 110), size_t(150));
    QCOMPARE(grownCapacity(100, 50), size_t(100));
}

// After a first build of each kind, building the same plots again
// allocates nothing (docs/ARCHITECTURE.md §5): the band, point and vertex
// buffers keep their capacity.
void TestChartGeometry::noAllocationAfterWarmUp()
{
    {
        // the counter counts
        osmtest::AllocationCounter counter;
        ::operator delete(::operator new(16));
        QCOMPARE(counter.count(), 1L);
    }

    const auto source = makeSource(16384, 48000, 9, 2.0);
    std::vector<Band> bands;
    std::vector<Analysis::TimePoint> points(16384);
    for (size_t i = 0; i < points.size(); ++i) {
        points[i] = {static_cast<float>(i) / 48.f - 170.f, std::sin(static_cast<float>(i))};
    }
    StripBuilder strip;
    QuadBuilder quads;
    std::vector<uchar> row(4 * 1024);
    const double w = 1200, h = 400;
    const LogMap x(20, 20000, 0, w);
    const LinearMap y(-180, 180, h, 0);

    auto buildAll = [&]() {
        for (auto type : {FrequencyPlotItem::Magnitude, FrequencyPlotItem::Phase, FrequencyPlotItem::Coherence,
                          FrequencyPlotItem::GroupDelay, FrequencyPlotItem::Rta}) {
            for (unsigned int ppo : {0u, 3u, 12u, 48u}) {
                for (auto style : {FrequencyPlotItem::RtaLine, FrequencyPlotItem::RtaBars}) {
                    FrequencyPlotItem::Settings s;
                    s.type = type;
                    s.pointsPerOctave = static_cast<int>(ppo);
                    s.rtaStyle = style;
                    s.showPeaks = true;
                    Analysis::bandLevels(source, ppo, FrequencyPlotItem::quantity(s), bands);
                    FrequencyPlotItem::build(s, bands, x, y, w, h, 2, Qt::red, strip, quads);
                    spectrogramRow(bands, 12, 96000, -90, 10, row.data(), 1024);
                }
            }
        }
        TimePlotItem::buildCurve(points, LinearMap(-170, 170, 0, w), LinearMap(-1, 1, h, 0), w, 2, Qt::red, strip);
        TimePlotItem::buildCurve(points, LinearMap(-5, 5, 0, w), LinearMap(-1, 1, h, 0), w, 2, Qt::red, strip);
    };
    buildAll();     // warm-up: the buffers grow to their largest
    long allocations = -1;
    {
        osmtest::AllocationCounter counter;
        buildAll();
        buildAll();
        allocations = counter.count();
    }
    QCOMPARE(allocations, 0L);
}

// The crosshair readout (DESIGN.md §5.5) and the values table (§5.2) read a
// trace through the same function (D39), so at a table frequency they show
// the same number, exactly: same bands, same arithmetic.
void TestChartGeometry::readoutReadsAsTheValuesTable()
{
    ChartTrace trace(makeSource(16384, 48000, 11, 2.5));
    trace.setName(QStringLiteral("A"));
    const QList<int> types {FrequencyPlotItem::Magnitude, FrequencyPlotItem::Phase, FrequencyPlotItem::Coherence,
                            FrequencyPlotItem::GroupDelay};
    CrosshairReadout readout;
    readout.setTraces({&trace});
    readout.setTypes(types);
    readout.setPointsPerOctave(24);
    ValuesTableModel table;
    table.setTraces({&trace});
    table.setPointsPerOctave(24);
    const auto &fs = ValuesTableModel::frequencies();
    for (qsizetype i = 0; i < types.size(); ++i) {
        table.setType(static_cast<FrequencyPlotItem::Type>(types[i]));
        for (const int row : {0, 7, 17, 30}) {
            readout.setFrequency(fs[row]);
            const float expected = table.value(row, 1);
            QVERIFY2(!std::isnan(expected), qPrintable(QString::number(fs[row])));
            COMPARE_EXACTLY(readout.value(0, static_cast<int>(i)), expected);
        }
    }
    // the row shows the table's text
    readout.setFrequency(1000);
    table.setType(FrequencyPlotItem::Magnitude);
    const auto row = readout.rows().value(0).toMap();
    QCOMPARE(row.value(QStringLiteral("name")).toString(), QStringLiteral("A"));
    QCOMPARE(row.value(QStringLiteral("values")).toStringList().value(0),
             table.data(table.index(17, 1)).toString());
    // Copy (§17.4): the table as shown, tab-separated, header first
    const auto lines = table.toText().split(QLatin1Char('\n'));
    QCOMPARE(lines.size(), table.rowCount() + 2);   // the header, the rows, a final newline
    QCOMPARE(lines.first(), QStringLiteral("Frequency\tA"));
    QCOMPARE(lines.at(18), table.data(table.index(17, 0)).toString() + QLatin1Char('\t')
                               + table.data(table.index(17, 1)).toString());
    QCOMPARE(lines.last(), QString());
    // hidden traces have no row
    trace.setVisible(false);
    QVERIFY(readout.rows().isEmpty());
}

// Between two bands the value is linear in log frequency (D39); the phase
// is interpolated as a complex value, so it takes the short way round.
// Tolerance: 1e-4 of the value, float rounding of log() and the products.
void TestChartGeometry::readoutInterpolatesBetweenBands()
{
    const auto source = makeSource(16384, 48000, 3);
    FrequencyPlotItem::Settings settings;
    settings.pointsPerOctave = 12;
    const auto bands = bandsOf(source, 12, BandQuantity::Magnitude);
    QVERIFY(bands.size() > 40);
    const auto &a = bands[30], &b = bands[31];
    const double mid = std::sqrt(double(a.centre) * double(b.centre));
    const float expected = (a.value + b.value) / 2;
    QVERIFY(std::abs(ValuesTableModel::valueAt(bands, mid, settings) - expected) <= 1e-4f * std::abs(expected) + 1e-6f);
    QVERIFY(std::abs(ValuesTableModel::valueAt(bands, b.centre, settings) - b.value) <= 1e-4f * std::abs(b.value) + 1e-6f);
    // outside the bands: no value
    QVERIFY(std::isnan(ValuesTableModel::valueAt(bands, bands.front().centre / 2, settings)));
    QVERIFY(std::isnan(ValuesTableModel::valueAt(bands, bands.back().centre * 2, settings)));

    // +170° and −170° meet at 180°, not at 0°
    std::vector<Band> phase(2);
    phase[0].centre = 1000;
    phase[1].centre = 2000;
    phase[0].phase.polar(static_cast<float>(170 * M_PI / 180));
    phase[1].phase.polar(static_cast<float>(-170 * M_PI / 180));
    settings.type = FrequencyPlotItem::Phase;
    const float half = ValuesTableModel::valueAt(phase, std::sqrt(2.0) * 1000, settings);
    QVERIFY2(std::abs(std::abs(half) - 180.f) < 1e-3f, qPrintable(QString::number(double(half))));

    // RTA in dB SPL is dBFS + 140, as the plot draws it
    settings.type = FrequencyPlotItem::Rta;
    const auto levels = bandsOf(source, 12, BandQuantity::Level);
    const float dbfs = ValuesTableModel::valueAt(levels, mid, settings);
    settings.rtaSpl = true;
    QCOMPARE(ValuesTableModel::valueAt(levels, mid, settings), dbfs + Analysis::SPL_OFFSET);
}

// The readout's header (§5.5): period and wavelength at 343 m/s
void TestChartGeometry::readoutPeriodAndWavelength()
{
    QCOMPARE(CrosshairReadout::period(1000), QStringLiteral("1.00 ms"));
    QCOMPARE(CrosshairReadout::period(50), QStringLiteral("20.0 ms"));
    QCOMPARE(CrosshairReadout::period(10000), QStringLiteral("100 µs"));
    QCOMPARE(CrosshairReadout::wavelength(1000, false), QStringLiteral("34.3 cm"));
    QCOMPARE(CrosshairReadout::wavelength(100, false), QStringLiteral("3.43 m"));
    QCOMPARE(CrosshairReadout::wavelength(25, false), QStringLiteral("13.7 m"));
    QCOMPARE(CrosshairReadout::wavelength(100, true), QStringLiteral("11.3 ft"));
    QCOMPARE(CrosshairReadout::wavelength(1000, true), QStringLiteral("1.13 ft"));
    QCOMPARE(CrosshairReadout::wavelength(10000, true), QStringLiteral("1.4 in"));
    CrosshairReadout readout;
    readout.setFrequency(1250);
    QCOMPARE(readout.frequencyText(), QStringLiteral("1.25 kHz"));
    readout.setFrequency(63);
    QCOMPARE(readout.frequencyText(), QStringLiteral("63.0 Hz"));
}

// The hover highlight (DESIGN.md §5.6) finds a trace where the plot draws
// it: the values table's reading, with the phase rotated and wrapped as
// the plot draws it and an RTA bar's top flat across its band
void TestChartGeometry::hoverReadsTheLineAsDrawn()
{
    const auto source = makeSource(16384, 48000, 3);
    FrequencyPlotItem::Settings settings;
    const auto bands = bandsOf(source, 12, BandQuantity::Magnitude);
    for (const double f : {50.0, 1000.0, 1234.5, 15000.0}) {
        // the same code as the readout, so exactly equal
        COMPARE_EXACTLY(FrequencyPlotItem::displayValue(settings, bands, f),
                        ValuesTableModel::valueAt(bands, f, settings));
    }
    QVERIFY(std::isnan(FrequencyPlotItem::displayValue(settings, bands, bands.back().centre * 2)));

    // 150° and 160°, rotated by 30°: 185° halfway, drawn at −175° or, with
    // "0 to 360", at 185°. 10⁻³° (1.7·10⁻⁵ rad) is far above the few ulps
    // of 1 (10⁻⁷ rad) that float polar(), rotate() and atan2() round by.
    std::vector<Band> phase(2);
    phase[0].centre = 1000;
    phase[1].centre = 2000;
    phase[0].phase.polar(static_cast<float>(150 * M_PI / 180));
    phase[1].phase.polar(static_cast<float>(160 * M_PI / 180));
    settings.type = FrequencyPlotItem::Phase;
    settings.phaseRotation = 30;
    const double half = std::sqrt(2.0) * 1000;
    const float wrapped = FrequencyPlotItem::displayValue(settings, phase, half);
    QVERIFY2(std::abs(wrapped + 175.f) < 1e-3f, qPrintable(QString::number(double(wrapped))));
    settings.phasePositive = true;
    const float positive = FrequencyPlotItem::displayValue(settings, phase, half);
    QVERIFY2(std::abs(positive - 185.f) < 1e-3f, qPrintable(QString::number(double(positive))));

    // a bar's top is its band's value from edge to edge, exactly; dB SPL
    // adds the offset the plot adds
    std::vector<Band> rta(2);
    rta[0].start = 900;
    rta[0].centre = 1000;
    rta[0].end = 1100;
    rta[0].value = -30;
    rta[1].start = 1100;
    rta[1].centre = 1200;
    rta[1].end = 1300;
    rta[1].value = -20;
    settings = {};
    settings.type = FrequencyPlotItem::Rta;
    settings.rtaStyle = FrequencyPlotItem::RtaBars;
    COMPARE_EXACTLY(FrequencyPlotItem::displayValue(settings, rta, 905), -30.f);
    COMPARE_EXACTLY(FrequencyPlotItem::displayValue(settings, rta, 1099), -30.f);
    COMPARE_EXACTLY(FrequencyPlotItem::displayValue(settings, rta, 1100), -20.f);
    QVERIFY(std::isnan(FrequencyPlotItem::displayValue(settings, rta, 1300)));
    settings.rtaSpl = true;
    COMPARE_EXACTLY(FrequencyPlotItem::displayValue(settings, rta, 1000), -30.f + Analysis::SPL_OFFSET);
}

// traceNear() over a plot without a window: the nearest line within the
// tolerance, nothing past it, and the one drawn on top of two equal
void TestChartGeometry::hoverFindsTheTraceUnderThePointer()
{
    const auto first = makeSource(16384, 48000, 3), second = makeSource(16384, 48000, 4);
    ChartTrace a(first), b(second), copy(first);
    FrequencyAxis axis;
    ValueAxis values;
    values.setLowerLimit(-60);
    values.setUpperLimit(60);
    values.setRange(-40, 40);
    FrequencyPlotItem plot;
    plot.setAxis(&axis);
    plot.setValueAxis(&values);
    plot.setSize(QSizeF(800, 400));
    plot.setTraces({&a, &b});

    // where each line is at x = 400, as the plot maps it
    FrequencyPlotItem::Settings settings;
    const double x = 400, f = axis.toFrequency(x, 800);
    const double ya = values.toPosition(FrequencyPlotItem::displayValue(settings, bandsOf(first, 12, BandQuantity::Magnitude), f), 400);
    const double yb = values.toPosition(FrequencyPlotItem::displayValue(settings, bandsOf(second, 12, BandQuantity::Magnitude), f), 400);
    QVERIFY2(std::abs(ya - yb) > 13, "the two lines must be apart for this test");
    QCOMPARE(plot.traceNear(x, ya, 6), &a);
    QCOMPARE(plot.traceNear(x, yb, 6), &b);
    // half a pixel inside and outside the 6 px, far from any rounding
    QCOMPARE(plot.traceNear(x, ya + 5.5, 6), &a);
    QCOMPARE(plot.traceNear(x, ya - 5.5, 6), &a);
    QCOMPARE(plot.traceNear(x, ya + (yb > ya ? -6.5 : 6.5), 6), nullptr);

    // two traces on one line: the later in the list, drawn on top
    plot.setTraces({&a, &copy});
    QCOMPARE(plot.traceNear(x, ya, 6), &copy);
    plot.setTraces({&copy, &a});
    QCOMPARE(plot.traceNear(x, ya, 6), &a);

    // a plot with no size or axes finds nothing
    FrequencyPlotItem bare;
    bare.setTraces({&a});
    QCOMPARE(bare.traceNear(x, ya, 6), nullptr);
}

QTEST_GUILESS_MAIN(TestChartGeometry)
#include "tst_chartgeometry.moc"
