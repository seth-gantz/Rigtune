// SPDX-License-Identifier: GPL-3.0-or-later
//
// Analysis::impulseCurve() and stepCurve() against OSM's renderers.
//
// The expected values come from the loops of ImpulseSeriesRenderer and
// StepSeriesRenderer::renderSeries() (src/chart/opengl/ on tests-ci),
// copied below with only the drawing removed. The functions under test use
// the same expressions in the same order and precision, so the tolerance
// is zero: any difference is a change of the math (CLAUDE.md rule 1).

#include <cmath>
#include <memory>
#include <random>
#include <vector>

#include <QtTest>

#include "abstract/source.h"
#include "analysis/timecurves.h"

namespace {

class TimeSource : public Abstract::Source
{
public:
    // An impulse response of `size` samples at `sampleRate`, starting at
    // -size/2 samples like a Measurement's: a decaying random tail plus a
    // DC offset, so that the dc terms matter.
    TimeSource(unsigned int size, unsigned int sampleRate, unsigned int seed, float dc)
        : Abstract::Source(nullptr)
    {
        std::mt19937 random(seed);
        std::normal_distribution<float> noise(0.f, 1.f);
        std::vector<TimeData> data(size);
        for (unsigned int i = 0; i < size; ++i) {
            const int n = static_cast<int>(i) - static_cast<int>(size / 2);
            data[i].time = 1000.f * static_cast<float>(n) / static_cast<float>(sampleRate);
            const float decay = n < 0 ? 0.001f : std::exp(-static_cast<float>(n) / 200.f);
            data[i].value = Complex(dc + decay * noise(random), 0.f);
        }
        setTimeDomainData(std::move(data));
    }
    Shared::Source clone() const override
    {
        return {};
    }
};

Shared::Source makeSource(unsigned int size, unsigned int seed, float dc)
{
    return Shared::Source(std::make_shared<TimeSource>(size, 48000, seed, dc));
}

// ImpulseSeriesRenderer::renderSeries() on tests-ci, drawing removed.
std::vector<Analysis::TimePoint> osmImpulse(const Shared::Source &source, bool log, bool normalized)
{
    const auto &m_source = source;
    std::vector<Analysis::TimePoint> out;
    float max = 0;
    if (normalized) {
        for (unsigned int i = 0; i < m_source->timeDomainSize(); ++i) {
            max = std::max(max, std::abs(m_source->impulseValue(i)));
        }
    } else {
        max = 1;
    }
    float dc =  (m_source->impulseValue(0) + m_source->impulseValue(m_source->timeDomainSize() - 1)) / 2;
    dc /= max;
    float value = 0;
    for (unsigned int i = 0; i < m_source->timeDomainSize(); ++i) {
        if (!log) {
            value = m_source->impulseValue(i) / max - dc;
        } else {
            value = 10 * std::log10(std::pow(m_source->impulseValue(i) / max - dc, 2));
        }
        out.push_back({m_source->impulseTime(i), value});
    }
    return out;
}

// StepSeriesRenderer::renderSeries() on tests-ci, drawing removed; the
// matrix translation by -offsetValue is applied to the values.
std::vector<Analysis::TimePoint> osmStep(const Shared::Source &source, float m_zero)
{
    const auto &m_source = source;
    std::vector<Analysis::TimePoint> out;
    float res = 0.f;
    float offsetValue = 0;
    float dcOffset = 0;
    for (unsigned int i = 1; i < m_source->timeDomainSize() / 4; ++i) {
        dcOffset += m_source->impulseValue(i);
    }
    dcOffset /= m_source->timeDomainSize() / 4.0;
    for (unsigned int i = 1; i < m_source->timeDomainSize() - 1; ++i) {
        res += m_source->impulseValue(i) - dcOffset;
        out.push_back({m_source->impulseTime(i), res});
        if (m_source->impulseTime(i) < m_zero) {
            offsetValue = res;
        }
    }
    for (auto &point : out) {
        point.value -= offsetValue;
    }
    return out;
}

bool sameFloat(float a, float b)
{
    return (std::isnan(a) && std::isnan(b)) || a == b;
}

} // namespace

class TestTimeCurves : public QObject
{
    Q_OBJECT

private slots:
    void impulseIsOsmExpression_data();
    void impulseIsOsmExpression();
    void stepIsOsmExpression_data();
    void stepIsOsmExpression();
    void emptySourceGivesNoPoints();
    void pointsKeepTheirCapacity();
};

void TestTimeCurves::impulseIsOsmExpression_data()
{
    QTest::addColumn<bool>("log");
    QTest::addColumn<bool>("normalized");
    QTest::addColumn<float>("dc");
    QTest::newRow("linear") << false << false << 0.01f;
    QTest::newRow("linear, normalized") << false << true << 0.01f;
    QTest::newRow("log") << true << false << 0.01f;
    QTest::newRow("log, normalized") << true << true << 0.01f;
    QTest::newRow("log, no dc") << true << true << 0.f;
}

void TestTimeCurves::impulseIsOsmExpression()
{
    QFETCH(bool, log);
    QFETCH(bool, normalized);
    QFETCH(float, dc);

    for (unsigned int size : {16384u, 1024u}) {
        const auto source = makeSource(size, 7 + size, dc);
        std::vector<Analysis::TimePoint> points;
        Analysis::impulseCurve(source, log ? Analysis::ImpulseScale::Log : Analysis::ImpulseScale::Linear,
                               normalized, points);
        const auto expected = osmImpulse(source, log, normalized);
        QCOMPARE(points.size(), expected.size());
        for (size_t i = 0; i < points.size(); ++i) {
            if (points[i].time != expected[i].time || !sameFloat(points[i].value, expected[i].value)) {
                QFAIL(qPrintable(QString("size %1, point %2: %3 ms %4, expected %5 ms %6")
                                 .arg(size).arg(i).arg(points[i].time).arg(points[i].value)
                                 .arg(expected[i].time).arg(expected[i].value)));
            }
        }
    }
}

void TestTimeCurves::stepIsOsmExpression_data()
{
    QTest::addColumn<float>("zero");
    QTest::newRow("zero at 0 ms") << 0.f;
    QTest::newRow("zero at 5 ms") << 5.f;
    QTest::newRow("zero before the start") << -1000.f;
}

void TestTimeCurves::stepIsOsmExpression()
{
    QFETCH(float, zero);

    for (unsigned int size : {16384u, 1024u, 3u}) {
        const auto source = makeSource(size, 11 + size, 0.02f);
        std::vector<Analysis::TimePoint> points;
        Analysis::stepCurve(source, zero, points);
        const auto expected = osmStep(source, zero);
        QCOMPARE(points.size(), expected.size());
        for (size_t i = 0; i < points.size(); ++i) {
            if (points[i].time != expected[i].time || !sameFloat(points[i].value, expected[i].value)) {
                QFAIL(qPrintable(QString("size %1, point %2: %3 ms %4, expected %5 ms %6")
                                 .arg(size).arg(i).arg(points[i].time).arg(points[i].value)
                                 .arg(expected[i].time).arg(expected[i].value)));
            }
        }
    }
}

void TestTimeCurves::emptySourceGivesNoPoints()
{
    std::vector<Analysis::TimePoint> points(5);
    Analysis::impulseCurve(Shared::Source(), Analysis::ImpulseScale::Linear, true, points);
    QVERIFY(points.empty());
    points.resize(5);
    Analysis::stepCurve(makeSource(2, 1, 0.f), 0.f, points);
    QVERIFY(points.empty());
}

void TestTimeCurves::pointsKeepTheirCapacity()
{
    const auto large = makeSource(4096, 3, 0.f);
    const auto small = makeSource(512, 4, 0.f);
    std::vector<Analysis::TimePoint> points;
    Analysis::impulseCurve(large, Analysis::ImpulseScale::Linear, true, points);
    const auto *data = points.data();
    const auto capacity = points.capacity();
    Analysis::impulseCurve(small, Analysis::ImpulseScale::Log, true, points);
    Analysis::stepCurve(large, 0.f, points);
    QCOMPARE(points.capacity(), capacity);
    QCOMPARE(points.data(), data);
}

QTEST_GUILESS_MAIN(TestTimeCurves)
#include "tst_timecurves.moc"
