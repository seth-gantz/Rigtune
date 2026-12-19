/**
 *  Meter (src/math/meter.cpp) and Leq (src/math/leq.cpp,
 *  integration_tree.cpp).
 *
 *  Meter: value() is the mean square over a rectangular window of the last
 *  0.125 s (Fast) or 1 s (Slow) of weighted samples, peakSquared() the
 *  largest squared sample in that window. Note that Fast/Slow are
 *  rectangular windows of length tau, not the exponential IEC 61672 time
 *  weightings; steady signals read the same either way, and the window shape
 *  is pinned below so that a change is a visible decision.
 *  Meter takes doubles, rounds each sample to float in the weighting stage
 *  and accumulates squares in double with compensated summation.
 *
 *  Leq: energy mean of one-second dB values over a sliding window
 *  (1 .. 120 min), summed in float in a binary tree of 4096 leaves.
 */
#include <cmath>
#include <limits>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/meter.h"
#include "math/leq.h"

namespace {

constexpr unsigned int kFs = 48000;
constexpr double kEpsF = 5.9604644775390625e-8;     // 2^-24

//! Relative error bound for a Meter mean square of float-rounded samples:
//! each sample is rounded to float once (2^-24) and squared (x2); the
//! double running sum contributes < 1e-11 over the windows used here.
constexpr double kMeterRelTol = 2 * kEpsF + 1e-11;

double sine(int n, double frequency, double amplitude)
{
    return amplitude * std::sin(2 * M_PI * frequency * n / kFs);
}

//! Leq tolerance in dB for a result near `level`: powf and the pairwise
//! float sum over <= 13 tree levels give <= 15 * 2^-24 relative error in the
//! energy (x 10/ln10 in dB); the final float log10 adds 2^-24 * |level|.
double leqTolerance(double level)
{
    return (15 * 10 / std::log(10.0) + std::abs(level)) * kEpsF;
}

double energyMeanDb(const std::vector<std::pair<int, double>> &segments, int window)
{
    double e = 0;
    for (const auto &s : segments) {
        e += s.first * std::pow(10.0, s.second / 10);
    }
    return 10 * std::log10(e / window);
}

} // namespace

class TestMeter : public QObject
{
    Q_OBJECT

private slots:
    // Meter
    void sineMeanSquareAndPeak_data();
    void sineMeanSquareAndPeak();
    void windowIsRectangular_data();
    void windowIsRectangular();
    void meanBeforeWindowFills();
    void weightingIsApplied();
    void nanSampleCountsAsZero();
    void peakAfterPeakLeavesWindow();
    void resetDiscardsHistory();
    void nanDoesNotLatchWeightedMeter();
    void timeNames();

    // Leq
    void leqSteadyLevel_data();
    void leqSteadyLevel();
    void leqTwoLevels();
    void leqWindowSlides();
    void leqPartialWindow();
    void leqTimeNames();
};

// ----------------------------------------------------------------- Meter

void TestMeter::sineMeanSquareAndPeak_data()
{
    QTest::addColumn<int>("time");
    QTest::addColumn<int>("window");
    QTest::newRow("Fast") << int(Meter::Fast) << int(kFs / 8);
    QTest::newRow("Slow") << int(Meter::Slow) << int(kFs);
}

// 1 kHz, amplitude 0.5, over whole periods: mean square A^2/2 = 0.125
// exactly, peak A^2 = 0.25 (sample 12 is the crest and exact in float).
void TestMeter::sineMeanSquareAndPeak()
{
    QFETCH(int, time);
    QFETCH(int, window);
    Meter meter(Weighting::Z, static_cast<Meter::Time>(time));
    meter.setSampleRate(kFs);
    for (int n = 0; n < 2 * window; ++n) {
        meter.add(sine(n, 1000, 0.5));
    }
    const double rel = std::abs(meter.value() / 0.125 - 1);
    qInfo("value %.12g (relative error %.3g, tolerance %.3g), peak %.12g", meter.value(), rel,
          kMeterRelTol, meter.peakSquared());
    QVERIFY2(rel <= kMeterRelTol, qPrintable(QString::number(meter.value(), 'g', 12)));
    QCOMPARE(meter.peakSquared(), 0.25);
    QVERIFY(std::abs(meter.dB() - 10 * std::log10(0.125)) <= kMeterRelTol * 10 / std::log(10.0));
    QVERIFY(std::abs(meter.peakdB() - 10 * std::log10(0.25)) <= 1e-12);
}

void TestMeter::windowIsRectangular_data()
{
    sineMeanSquareAndPeak_data();
}

// Characterisation of the window shape: after a full window of silence,
// a 0.5 step reads (k / window) * 0.25 after k samples, i.e. half of the
// final value at half the window (an IEC exponential time weighting would
// read 1 - e^-0.5 = 39 % there). Values are 0.25 and 0, so the running sum
// is exact; tolerance 1e-12 relative covers only the final division.
void TestMeter::windowIsRectangular()
{
    QFETCH(int, time);
    QFETCH(int, window);
    Meter meter(Weighting::Z, static_cast<Meter::Time>(time));
    meter.setSampleRate(kFs);
    for (int n = 0; n < window; ++n) {
        meter.add(0.0);
    }
    for (int n = 0; n < window / 2; ++n) {
        meter.add(0.5);
    }
    QVERIFY2(std::abs(meter.value() / 0.125 - 1) <= 1e-12, qPrintable(QString::number(meter.value())));
    for (int n = 0; n < window / 2; ++n) {
        meter.add(0.5);
    }
    QVERIFY2(std::abs(meter.value() / 0.25 - 1) <= 1e-12, qPrintable(QString::number(meter.value())));
    // One more zero pushes the oldest 0.5 out: this pins the window length
    // to exactly `window` samples.
    meter.add(0.0);
    const double expect = 0.25 * (window - 1) / window;
    QVERIFY2(std::abs(meter.value() / expect - 1) <= 1e-12, qPrintable(QString::number(meter.value(), 'g', 12)));
}

// Before the window has filled once, value() averages over the samples
// received so far (not over the full window).
void TestMeter::meanBeforeWindowFills()
{
    Meter meter(Weighting::Z, Meter::Slow);
    meter.setSampleRate(kFs);
    for (int n = 0; n < 100; ++n) {
        meter.add(0.5);
    }
    QCOMPARE(meter.value(), 0.25);
}

// The meter must apply its weighting: A-weighted 100 Hz reads -19.1 dB
// relative to Z. Tolerance: the IEC 61672 class 1 limit at 100 Hz (+-1 dB);
// the exact response is covered by tst_weighting.
void TestMeter::weightingIsApplied()
{
    Meter z(Weighting::Z, Meter::Slow), a(Weighting::A, Meter::Slow);
    z.setSampleRate(kFs);
    a.setSampleRate(kFs);
    for (int n = 0; n < 3 * int(kFs); ++n) {
        const double x = sine(n, 100, 0.5);
        z.add(x);
        a.add(x);
    }
    const double relative = a.dB() - z.dB();
    qInfo("A - Z at 100 Hz: %.3f dB (table -19.1 dB)", relative);
    QVERIFY2(std::abs(relative + 19.1) <= 1.0, qPrintable(QString::number(relative)));
}

// A NaN sample is counted as a zero sample (Z weighting passes it through,
// Meter::add replaces NaN squares with 0). This check uses std::isnan on
// every platform, so it is not affected by #138.
void TestMeter::nanSampleCountsAsZero()
{
    Meter meter(4);
    meter.add(1.0);
    meter.add(1.0);
    meter.add(std::numeric_limits<double>::quiet_NaN());
    meter.add(1.0);
    QCOMPARE(meter.value(), 0.75);
    QCOMPARE(meter.peakSquared(), 1.0);
}

// When the peak sample leaves the window, the peak must become the largest
// sample still in the window. Meter instead restarts from the newest
// sample, so the peak under-reads until a larger sample arrives.
// Untracked U3.
void TestMeter::peakAfterPeakLeavesWindow()
{
    Meter meter(4);                     // window of 4 samples, Z weighting
    for (double x : {3.0, 2.0, 1.0, 1.0, 0.5}) {
        meter.add(x);
    }
    // window now holds 2, 1, 1, 0.5
    qInfo("peakSquared %.4g after the peak left the window; largest in window is 4", meter.peakSquared());
    OSM_EXPECT_FAIL_UNTRACKED("", "U3");
    QCOMPARE(meter.peakSquared(), 4.0);
}

// After reset() the meter must only reflect new samples. Circular::clear()
// (used by reset()) empties the vector but replace() keeps writing into its
// old storage, so the samples from before the reset are subtracted again
// during the first window and the level reads low (here 0, i.e. -inf dB).
// Measurement resets its level meters on activation, on error and on
// reset. Untracked U4. (Circular::resize() also ends in clear(), so every
// Circular accesses elements past size(): ASan with -D_GLIBCXX_SANITIZE_VECTOR
// reports container-overflow in Circular::replace() on the first add().)
void TestMeter::resetDiscardsHistory()
{
    Meter meter(Weighting::Z, Meter::Fast);
    meter.setSampleRate(kFs);
    for (int n = 0; n < int(kFs / 8); ++n) {
        meter.add(0.5);
    }
    meter.reset();
    for (int n = 0; n < 1000; ++n) {
        meter.add(0.5);
    }
    qInfo("value after reset and 1000 samples of 0.5: %.6g (expected 0.25)", meter.value());
    OSM_EXPECT_FAIL_UNTRACKED("", "U4");
    QVERIFY2(std::abs(meter.value() / 0.25 - 1) <= 1e-12, qPrintable(QString::number(meter.value())));
}

// One NaN input sample must not disable an A/B/C-weighted meter. The NaN
// enters the weighting IIR state, every later output is NaN, and Meter
// counts NaN as 0, so the meter reads 0 until the sample rate is set again.
// Expected: after the NaN has left the window, the level is back to the
// pre-NaN value (tolerance: 1% of the mean square, far above float effects,
// far below the 100% loss). Untracked U5.
void TestMeter::nanDoesNotLatchWeightedMeter()
{
    Meter meter(Weighting::A, Meter::Fast);
    meter.setSampleRate(kFs);
    int n = 0;
    for (; n < int(kFs); ++n) {
        meter.add(sine(n, 1000, 0.5));
    }
    const double before = meter.value();
    meter.add(std::numeric_limits<double>::quiet_NaN());
    for (++n; n < 2 * int(kFs); ++n) {
        meter.add(sine(n, 1000, 0.5));
    }
    qInfo("A-weighted value before NaN %.6g, 1 s after %.6g", before, meter.value());
    OSM_EXPECT_FAIL_UNTRACKED("", "U5");
    QVERIFY2(std::abs(meter.value() / before - 1) <= 0.01, qPrintable(QString::number(meter.value())));
}

// Names are stored in project files.
void TestMeter::timeNames()
{
    QCOMPARE(Meter::timeName(Meter::Fast), QString("Fast"));
    QCOMPARE(Meter::timeName(Meter::Slow), QString("Slow"));
    QCOMPARE(Meter::timeByName("Slow"), Meter::Slow);
    QCOMPARE(Meter::availableTimes().toStringList(), QStringList({"Fast", "Slow"}));
}

// ------------------------------------------------------------------- Leq

void TestMeter::leqSteadyLevel_data()
{
    QTest::addColumn<QString>("time");
    QTest::addColumn<int>("seconds");
    for (int minutes : {1, 5, 10, 15, 30, 60, 120}) {
        const QString name = QString("%1 min").arg(minutes, 3);
        QTest::newRow(qPrintable(name.trimmed())) << name << minutes * 60;
    }
}

// A steady 94 dB over twice the window (so the circular buffer wraps) must
// read 94 dB. 120 min: the tree has 4096 leaves, so seconds 4097..7200 of
// the window are dropped while the sum is still divided by 7200, and the
// result is 10 log10(4096 / 7200) = -2.45 dB low. 120 min is the default
// window (Leq() uses the largest). Untracked U6.
void TestMeter::leqSteadyLevel()
{
    QFETCH(QString, time);
    QFETCH(int, seconds);
    math::Leq leq;
    leq.setTime(time);
    QCOMPARE(leq.timeName(), time);
    for (int s = 0; s < 2 * seconds; ++s) {
        leq.addOneSecondValue(94.f);
    }
    const double value = leq.value();
    qInfo("Leq %.6f dB (tolerance %.2g dB)", value, leqTolerance(94));
    if (seconds > 4096) {
        OSM_EXPECT_FAIL_UNTRACKED("120 min", "U6");
    }
    QVERIFY2(std::abs(value - 94) <= leqTolerance(94), qPrintable(QString::number(value, 'f', 6)));
}

// 30 s at 90 dB and 30 s at 80 dB: energy mean 87.4036 dB.
void TestMeter::leqTwoLevels()
{
    math::Leq leq;
    leq.setTime("  1 min");
    for (int s = 0; s < 30; ++s) {
        leq.addOneSecondValue(90.f);
    }
    for (int s = 0; s < 30; ++s) {
        leq.addOneSecondValue(80.f);
    }
    const double expect = energyMeanDb({{30, 90}, {30, 80}}, 60);
    QVERIFY2(std::abs(leq.value() - expect) <= leqTolerance(expect),
             qPrintable(QString("%1, expected %2").arg(leq.value()).arg(expect)));
}

// Older values leave the window: 60 s at 80 dB, then 30 s at 90 dB, reads
// the last minute (30 s at 80, 30 s at 90); another 30 s at 90 reads 90.
void TestMeter::leqWindowSlides()
{
    math::Leq leq;
    leq.setTime("  1 min");
    for (int s = 0; s < 60; ++s) {
        leq.addOneSecondValue(80.f);
    }
    for (int s = 0; s < 30; ++s) {
        leq.addOneSecondValue(90.f);
    }
    const double mixed = energyMeanDb({{30, 90}, {30, 80}}, 60);
    QVERIFY2(std::abs(leq.value() - mixed) <= leqTolerance(mixed), qPrintable(QString::number(leq.value())));
    for (int s = 0; s < 30; ++s) {
        leq.addOneSecondValue(90.f);
    }
    QVERIFY2(std::abs(leq.value() - 90) <= leqTolerance(90), qPrintable(QString::number(leq.value())));
}

// Characterisation: until the window has filled, the energy sum is divided
// by the full window length, so 30 s of 90 dB in a 1 min window reads
// 90 + 10 log10(30/60) = 86.99 dB (an elapsed-time average would read 90).
void TestMeter::leqPartialWindow()
{
    math::Leq leq;
    leq.setTime("  1 min");
    for (int s = 0; s < 30; ++s) {
        leq.addOneSecondValue(90.f);
    }
    const double expect = energyMeanDb({{30, 90}}, 60);
    QVERIFY2(std::abs(leq.value() - expect) <= leqTolerance(expect), qPrintable(QString::number(leq.value())));
}

// Names (with their leading spaces) are shown in the UI and saved in
// project files; availableTimes() is sorted as strings.
void TestMeter::leqTimeNames()
{
    const QStringList expected = {"  1 min", "  5 min", " 10 min", " 15 min", " 30 min", " 60 min", "120 min"};
    QCOMPARE(math::Leq::availableTimes().toStringList(), expected);
    math::Leq leq;
    QCOMPARE(leq.timeName(), QString("120 min"));       // default: the longest window
    leq.setTime("no such time");
    QCOMPARE(leq.timeName(), QString("120 min"));       // unknown names are ignored
}

QTEST_GUILESS_MAIN(TestMeter)
#include "tst_meter.moc"
