// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The SPL meter values (engine/analysis/levels, ARCHITECTURE T20): which
 *  level of a source each meter shows, and how it is converted. OSM
 *  computed these in its chart code (src/chart/meterplot.cpp on tests-ci);
 *  the engine functions keep those expressions.
 *
 *  The fake source returns a different level for every curve, time and
 *  kind (level or peak), so reading the wrong one fails. The inputs are
 *  chosen so that the float results are exact unless a comment says
 *  otherwise; exact comparisons then need no tolerance.
 */
#include <cmath>
#include <limits>

#include <QtTest>

#include "abstract/source.h"
#include "analysis/levels.h"
#include "math/leq.h"

namespace {

constexpr double kEpsF = 5.9604644775390625e-8;     // 2^-24

class FakeSource : public Abstract::Source
{
public:
    FakeSource() : Abstract::Source(nullptr) {}

    // A distinct, exactly representable value per curve and time:
    // level -40 - 4 * curve - time (time: Fast 0, Slow 1), peak 10 dB above.
    float level(const Weighting::Curve curve, const Meter::Time time) const override
    {
        return -40.f - 4.f * curve - time + m_shift;
    }
    float peak(const Weighting::Curve curve, const Meter::Time time) const override
    {
        return level(curve, time) + 10.f;
    }
    float referenceLevel() const override
    {
        return m_reference;
    }
    Shared::Source clone() const override
    {
        return {};
    }

    float m_reference = -10.f;
    float m_shift = 0.f;
};

Analysis::LevelSelection select(Analysis::LevelQuantity quantity, Weighting::Curve curve,
                                Meter::Time time, Analysis::LevelScale scale)
{
    Analysis::LevelSelection selection;
    selection.quantity = quantity;
    selection.curve = curve;
    selection.time = time;
    selection.scale = scale;
    return selection;
}

} // namespace

class TestLevels : public QObject
{
    Q_OBJECT

private slots:
    void rmsAndPeak_data();
    void rmsAndPeak();
    void crest();
    void gainUsesZSlow();
    void thdn();
    void delay();
    void notApplicable();
    void leqReadsFastOncePerSecond();
    void peakHold();
};

void TestLevels::rmsAndPeak_data()
{
    QTest::addColumn<int>("curve");
    QTest::addColumn<int>("time");
    for (auto curve : {Weighting::A, Weighting::C, Weighting::Z}) {
        for (auto time : {Meter::Fast, Meter::Slow}) {
            QTest::newRow(qPrintable(Weighting::curveName(curve) + " " + Meter::timeName(time)))
                    << int(curve) << int(time);
        }
    }
}

// RMS and Peak read the chosen curve and time; SPL adds 140 dB, dBFS
// nothing. All values are small integers, exact in float.
void TestLevels::rmsAndPeak()
{
    QFETCH(int, curve);
    QFETCH(int, time);
    const auto c = static_cast<Weighting::Curve>(curve);
    const auto t = static_cast<Meter::Time>(time);
    FakeSource source;
    const float level = source.level(c, t);

    using Analysis::LevelQuantity;
    using Analysis::LevelScale;
    QCOMPARE(Analysis::currentLevel(source, select(LevelQuantity::RMS, c, t, LevelScale::dBFS)), level);
    QCOMPARE(Analysis::currentLevel(source, select(LevelQuantity::RMS, c, t, LevelScale::SPL)),
             level + 140.f);
    QCOMPARE(Analysis::currentLevel(source, select(LevelQuantity::Peak, c, t, LevelScale::dBFS)),
             level + 10.f);
    QCOMPARE(Analysis::currentLevel(source, select(LevelQuantity::Peak, c, t, LevelScale::SPL)),
             level + 150.f);
}

// Crest factor is peak - RMS of the same curve and time, and ignores the
// scale.
void TestLevels::crest()
{
    FakeSource source;
    for (auto scale : {Analysis::LevelScale::dBFS, Analysis::LevelScale::SPL}) {
        QCOMPARE(Analysis::currentLevel(source, select(Analysis::LevelQuantity::Crest, Weighting::C,
                                                       Meter::Fast, scale)), 10.f);
    }
}

// Gain is the Z-weighted slow level minus the reference level, whatever
// curve, time and scale are chosen: Z Slow is -40 - 4 * 4 - 1 = -57.
void TestLevels::gainUsesZSlow()
{
    FakeSource source;
    QCOMPARE(source.level(Weighting::Z, Meter::Slow), -57.f);
    QCOMPARE(Analysis::currentLevel(source, select(Analysis::LevelQuantity::Gain, Weighting::A,
                                                   Meter::Fast, Analysis::LevelScale::SPL)), -47.f);
}

// THD+N = 100 * 10^(gain / 20) percent, gain from Z Slow as above. A gain
// of -40 dB is 1 %, -60 dB is 0.1 %. Tolerance: the exponent is exact
// (gain / 20 is an integer), pow runs in double, and the result is rounded
// to float once: 2^-24 relative.
void TestLevels::thdn()
{
    FakeSource source;
    source.m_reference = -57.f + 40.f;           // gain -40 dB
    const float onePercent = Analysis::currentLevel(
                source, select(Analysis::LevelQuantity::THDN, Weighting::A, Meter::Fast,
                               Analysis::LevelScale::SPL));
    QVERIFY2(std::abs(onePercent / 1.0 - 1) <= kEpsF, qPrintable(QString::number(onePercent, 'g', 9)));

    QVERIFY(std::abs(Analysis::thdnPercent(-60.f, 0.f) / 0.1 - 1) <= kEpsF);
    QVERIFY(std::abs(Analysis::thdnPercent(0.f, 0.f) / 100.0 - 1) <= kEpsF);
}

// Samples to milliseconds: 480 samples at 48 kHz is 10 ms, 441 at
// 44.1 kHz is 10 ms. Tolerance: samples * 1000.f is exact here, the
// division rounds once: 2^-24 relative.
void TestLevels::delay()
{
    QVERIFY(std::abs(Analysis::delayMilliseconds(480, 48000) / 10.0 - 1) <= kEpsF);
    QVERIFY(std::abs(Analysis::delayMilliseconds(441, 44100) / 10.0 - 1) <= kEpsF);
    QCOMPARE(Analysis::delayMilliseconds(-48, 48000), -1.f);
    QCOMPARE(Analysis::delayMilliseconds(0, 96000), 0.f);
}

// Leq has no current value (LeqMeter), and Delay exists only for
// Measurements.
void TestLevels::notApplicable()
{
    FakeSource source;
    QVERIFY(std::isnan(Analysis::currentLevel(source, select(Analysis::LevelQuantity::Leq, Weighting::A,
                                                             Meter::Slow, Analysis::LevelScale::SPL))));
    QVERIFY(std::isnan(Analysis::currentLevel(source, select(Analysis::LevelQuantity::Delay, Weighting::A,
                                                             Meter::Slow, Analysis::LevelScale::SPL))));
}

// LeqMeter adds the Fast level of its curve each second and reports in dB
// SPL. A math::Leq fed the same values gives the reference; the arithmetic
// is identical, so the comparison is exact. The source changes level every
// second so that the window contents matter.
void TestLevels::leqReadsFastOncePerSecond()
{
    FakeSource source;
    Analysis::LeqMeter meter;
    meter.setCurve(Weighting::C);
    meter.setTime("  1 min");
    QCOMPARE(meter.timeName(), QString("  1 min"));

    math::Leq reference;
    reference.setTime("  1 min");
    for (int second = 0; second < 90; ++second) {
        source.m_shift = static_cast<float>(second % 7);
        meter.addSecond(source);
        reference.addOneSecondValue(source.level(Weighting::C, Meter::Fast));
    }
    QCOMPARE(meter.value(), reference.value() + 140.f);
}

void TestLevels::peakHold()
{
    Analysis::PeakHold hold;
    QCOMPARE(hold.apply(-20.f), -20.f);
    QCOMPARE(hold.apply(-30.f), -20.f);
    QCOMPARE(hold.apply(-10.f), -10.f);
    hold.reset();
    QCOMPARE(hold.apply(-30.f), -30.f);
    QCOMPARE(hold.apply(-std::numeric_limits<float>::infinity()), -30.f);
}

QTEST_GUILESS_MAIN(TestLevels)
#include "tst_levels.moc"
