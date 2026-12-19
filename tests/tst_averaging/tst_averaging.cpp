/**
 *  Averaging<T> (src/math/averaging.cpp): FIFO running mean per bin.
 *
 *  Values used here (small integers and halves) are exact in float, so
 *  results are compared exactly: the running sum and the final division are
 *  exact for these inputs, and any deviation is a logic change.
 */
#include <cmath>
#include <limits>

#include <QtTest>

#include "testutil.h"
#include "math/averaging.h"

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
};

// The #138 expected failures depend on the WIN64 macro, which qmake's MSVC
// x64 mkspec defines. If a toolchain stopped defining it, the Windows code
// path would silently go untested and the expected failure would vanish.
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
    OSM_EXPECT_FAIL_138("");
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
    OSM_EXPECT_FAIL_138("");
    QVERIFY2(value == 2.f, qPrintable(QString("expected 2 after the NaN left the window, got %1").arg(value)));
}

QTEST_GUILESS_MAIN(TestAveraging)
#include "tst_averaging.moc"
