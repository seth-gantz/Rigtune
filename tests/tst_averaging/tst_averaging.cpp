/**
 *  Averaging<T> (src/math/averaging.cpp): FIFO running mean per bin.
 *
 *  Values used here (small integers and halves) are exact in float, so
 *  results are compared exactly: the running sum and the final division are
 *  exact for these inputs, and any deviation is a logic change.
 *
 *  Also Filter::BesselLPF (math/bessellpf.h), the "LPF" averaging type: its
 *  gain at DC (lpfAveragingHasUnityGain).
 */
#include <cmath>
#include <limits>

#include <QtTest>

#include "testutil.h"
#include "math/averaging.h"
#include "math/bessellpf.h"

class TestAveraging : public QObject
{
    Q_OBJECT

private slots:
    void win64MacroOnMsvcX64();
    void floatMean();
    void floatDepthEvictsOldest();
    void floatDepthReductionAppliesOnNextAppend();
    void floatReset();
    void binsAreIndependent();
    void complexMean();
    void unsignedMeanTruncates();
    void nanIsSkippedOnAppend();
    void nanLeavesWindowCleanly();
    void lpfAveragingHasUnityGain_data();
    void lpfAveragingHasUnityGain();
};

// qmake's MSVC x64 mkspec defines WIN64, and the app's Windows-only NaN
// checks (#138, since removed) were compiled under it. If a toolchain stopped
// defining it, any future WIN64-only code would silently go untested. CI
// checks this test's output line on Windows.
void TestAveraging::win64MacroOnMsvcX64()
{
#if defined(_MSC_VER) && defined(_WIN64) && !defined(WIN64)
    QFAIL("MSVC x64 build without WIN64 defined: the app's Windows-only code is not being tested");
#endif
    qInfo("WIN64 code path compiled: %s", osmtest::kWin64CodePath ? "yes" : "no");
}

void TestAveraging::floatMean()
{
    Averaging<float> avg;
    avg.setSize(1);
    avg.setDepth(10);
    for (int v = 1; v <= 10; ++v) {
        avg.append(0, static_cast<float>(v));
    }
    QCOMPARE(avg.value(0), 5.5f);
}

void TestAveraging::floatDepthEvictsOldest()
{
    Averaging<float> avg;
    avg.setSize(1);
    avg.setDepth(4);
    for (int v = 1; v <= 10; ++v) {
        avg.append(0, static_cast<float>(v));
    }
    QCOMPARE(avg.value(0), 8.5f);               // (7 + 8 + 9 + 10) / 4
}

// Characterisation: setDepth() does not trim the FIFO; trimming happens on
// the next append.
void TestAveraging::floatDepthReductionAppliesOnNextAppend()
{
    Averaging<float> avg;
    avg.setSize(1);
    avg.setDepth(4);
    for (int v = 1; v <= 10; ++v) {
        avg.append(0, static_cast<float>(v));
    }
    avg.setDepth(2);
    QCOMPARE(avg.value(0), 8.5f);
    avg.append(0, 11.f);
    QCOMPARE(avg.value(0), 10.5f);              // (10 + 11) / 2
}

void TestAveraging::floatReset()
{
    Averaging<float> avg;
    avg.setSize(2);
    avg.setDepth(3);
    avg.append(0, 4.f);
    avg.append(1, 6.f);
    avg.reset();
    QCOMPARE(avg.value(0), 0.f);
    QCOMPARE(avg.value(1), 0.f);
    avg.append(0, 2.f);
    QCOMPARE(avg.value(0), 2.f);
}

void TestAveraging::binsAreIndependent()
{
    Averaging<float> avg;
    avg.setSize(3);
    avg.setDepth(2);
    avg.append(0, 1.f);
    avg.append(1, 10.f);
    avg.append(1, 20.f);
    avg.append(2, -4.f);
    QCOMPARE(avg.value(0), 1.f);
    QCOMPARE(avg.value(1), 15.f);
    QCOMPARE(avg.value(2), -4.f);
}

void TestAveraging::complexMean()
{
    Averaging<Complex> avg;
    avg.setSize(1);
    avg.setDepth(2);
    avg.append(0, Complex(1.f, 2.f));
    avg.append(0, Complex(3.f, -2.f));
    QCOMPARE(avg.value(0).real, 2.f);
    QCOMPARE(avg.value(0).imag, 0.f);
    avg.append(0, Complex(5.f, 4.f));           // evicts (1, 2)
    QCOMPARE(avg.value(0).real, 4.f);
    QCOMPARE(avg.value(0).imag, 1.f);
}

// Characterisation: the unsigned specialisation uses integer division.
void TestAveraging::unsignedMeanTruncates()
{
    Averaging<unsigned int> avg;
    avg.setSize(1);
    avg.setDepth(2);
    avg.append(0, 1u);
    avg.append(0, 2u);
    QCOMPARE(avg.value(0), 1u);
}

// #138, site averaging.cpp append(): NaN must not enter the running sum.
// Measurement feeds magnitude = |A| / |B|, which is 0/0 = NaN when both
// channels are silent in a bin.
void TestAveraging::nanIsSkippedOnAppend()
{
    Averaging<float> avg;
    avg.setSize(1);
    avg.setDepth(8);
    avg.append(0, 1.f);
    avg.append(0, 2.f);
    avg.append(0, std::numeric_limits<float>::quiet_NaN());
    avg.append(0, 3.f);
    const float value = avg.value(0);
    QVERIFY2(value == 2.f, qPrintable(QString("mean of finite values should be 2, got %1").arg(value)));
}

// #138, site averaging.cpp checkDepth(): once the NaN has been pushed out of
// the window the average must be finite again. On Windows it stays NaN until
// the averaging is reset ("never leaves").
void TestAveraging::nanLeavesWindowCleanly()
{
    Averaging<float> avg;
    avg.setSize(1);
    avg.setDepth(3);
    avg.append(0, std::numeric_limits<float>::quiet_NaN());
    avg.append(0, 1.f);
    avg.append(0, 2.f);
    avg.append(0, 3.f);                         // the NaN leaves the window here
    const float value = avg.value(0);
    QVERIFY2(value == 2.f, qPrintable(QString("expected 2 after the NaN left the window, got %1").arg(value)));
}

void TestAveraging::lpfAveragingHasUnityGain_data()
{
    QTest::addColumn<int>("frequency");
    QTest::addRow("1/4 Hz") << int(Filter::Frequency::FourthHz);
    QTest::addRow("1/2 Hz") << int(Filter::Frequency::HalfHz);
    QTest::addRow("1 Hz") << int(Filter::Frequency::OneHz);
}

// The LPF averaging must pass a steady value unchanged. Measurement filters
// every bin's magnitude, module, phase and impulse sample with it, once per
// transform (80 ms). After 10000 steps of a constant input (the slowest
// filter's largest pole has radius 0.887, so its transient is below 1e-6
// after 115 steps) the mean of 1000 outputs is its gain at DC, with the
// float recursion's rounding averaged out.
//
// Tolerance 0.001 dB, a requirement: ten times finer than the 0.01 dB the
// app displays.
//
// U16: the 1/4 Hz filter (the default) passes about 1.0017, +0.015 dB. Its five
// feedback coefficients sum to 1 - 2.4e-4, and rounding each to float moves
// that small difference by 0.17 %; the gain, from the decimal coefficients,
// no longer matches. The decimal coefficients give exactly 1 (in double).
void TestAveraging::lpfAveragingHasUnityGain()
{
    QFETCH(int, frequency);
    Filter::BesselLPF<float> filter;
    filter.setFrequency(static_cast<Filter::Frequency>(frequency));
    for (int i = 0; i < 10000; ++i) {
        filter(1.f);
    }
    double sum = 0;
    for (int i = 0; i < 1000; ++i) {
        sum += filter(1.f);
    }
    const double gain = osmtest::db20(sum / 1000);
    qInfo("gain at DC: %+.4f dB", gain);
    if (frequency == Filter::Frequency::FourthHz) {
        OSM_EXPECT_FAIL_UNTRACKED("1/4 Hz", "U16");
    }
    QVERIFY2(std::abs(gain) <= 0.001, qPrintable(QString("%1 dB").arg(gain)));
}

QTEST_GUILESS_MAIN(TestAveraging)
#include "tst_averaging.moc"
