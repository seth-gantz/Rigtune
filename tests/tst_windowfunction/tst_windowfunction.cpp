/**
 *  WindowFunction (src/math/windowfunction.cpp) against scipy.signal.windows
 *  (tests/reference/windows.json; see generate.py for how each window is
 *  built).
 *
 *  get(k) = pointGain(k, N) / gain, gain = mean of pointGain over the window.
 *  pointGain is evaluated in double and rounded to float (eps relative); the
 *  mean is accumulated in float over N terms (worst case N * eps relative),
 *  then one float division (eps). Tolerance per sample:
 *      |get(k) - ref| <= (N + 2) * eps * |ref| + 1e-12,
 *  eps = 2^-24. The 1e-12 floor covers samples whose exact value is 0
 *  (window edges), where both sides are double-precision cancellation
 *  residues (sum of |coefficients| <= 8, gain >= 0.1, so < 2e-14).
 *  A wrong coefficient, sign, periodic/symmetric mix-up or a different
 *  normalisation changes samples by >= 1e-3 relative.
 */
#include <cmath>

#include <QtTest>

#include "testutil.h"
#include "math/windowfunction.h"

namespace {
constexpr double kEps = 5.9604644775390625e-8;      // 2^-24
}

class TestWindowFunction : public QObject
{
    Q_OBJECT

private slots:
    void typesInReferenceOrder();
    void normalizedMatchesScipy_data();
    void normalizedMatchesScipy();
    void setTypeRecalculates();
};

// The reference is keyed by type name in enum order; make sure both agree
// before comparing numbers.
void TestWindowFunction::typesInReferenceOrder()
{
    OSM_LOAD_REFERENCE(ref, "windows.json");
    const auto types = ref["types"].toArray();
    QCOMPARE(types.size(), 7);
    const QStringList expected = {"Rectangular", "Hann", "Hamming", "FlatTop",
                                  "BlackmanHarris", "HFT223D", "Exponental"
                                 };
    for (int i = 0; i < types.size(); ++i) {
        QCOMPARE(types[i].toString(), expected[i]);
    }
    QCOMPARE(int(WindowFunction::Exponental), 6);
}

void TestWindowFunction::normalizedMatchesScipy_data()
{
    QTest::addColumn<int>("type");
    QTest::addColumn<int>("size");
    const QStringList names = {"Rectangular", "Hann", "Hamming", "FlatTop",
                               "BlackmanHarris", "HFT223D", "Exponental"
                              };
    for (int t = 0; t < names.size(); ++t) {
        for (int n : {8, 63, 1024}) {
            QTest::addRow("%s N=%d", qPrintable(names[t]), n) << t << n;
        }
    }
}

void TestWindowFunction::normalizedMatchesScipy()
{
    QFETCH(int, type);
    QFETCH(int, size);
    OSM_LOAD_REFERENCE(ref, "windows.json");
    const QString name = ref["types"].toArray()[type].toString();
    const auto entry = ref["windows"].toObject()[name].toObject()[QString::number(size)].toObject();
    const auto expect = osmtest::toVector(entry["normalized"]);
    const double expectGain = entry["gain"].toDouble();
    QCOMPARE(int(expect.size()), size);

    WindowFunction window(static_cast<WindowFunction::Type>(type));
    window.setSize(static_cast<unsigned int>(size));
    QCOMPARE(window.size(), static_cast<unsigned int>(size));

    const double relTol = (size + 2) * kEps;
    double worst = 0;
    for (int k = 0; k < size; ++k) {
        const double got = window.get(static_cast<unsigned int>(k));
        const double err = std::abs(got - expect[k]);
        const double tol = relTol * std::abs(expect[k]) + 1e-12;
        worst = std::max(worst, err / (std::abs(expect[k]) + 1e-300));
        if (err > tol) {
            QFAIL(qPrintable(QString("k = %1: %2, expected %3 (|diff| %4, tolerance %5)")
                             .arg(k).arg(got, 0, 'g', 10).arg(expect[k], 0, 'g', 10).arg(err).arg(tol)));
        }
    }
    // gain(): coherent gain, float mean of N doubles rounded to float.
    const double gainErr = std::abs(window.gain() / expectGain - 1);
    QVERIFY2(gainErr <= relTol, qPrintable(QString("gain %1, expected %2").arg(window.gain()).arg(expectGain)));
    qInfo("max relative error %.3g, gain error %.3g (tolerance %.3g)", worst, gainErr, relTol);
}

// setType() must recompute the stored samples for the current size.
void TestWindowFunction::setTypeRecalculates()
{
    WindowFunction window(WindowFunction::Rectangular);
    window.setSize(8);
    QCOMPARE(window.get(0), 1.f);
    window.setType(WindowFunction::Hann);
    QCOMPARE(window.type(), WindowFunction::Hann);
    QCOMPARE(window.get(0), 0.f);             // Hann edge, exact
    QCOMPARE(window.get(4), 2.f);             // centre / mean = 1 / 0.5, exact
}

QTEST_GUILESS_MAIN(TestWindowFunction)
#include "tst_windowfunction.moc"
