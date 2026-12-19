/**
 *  BiQuad and the RBJ-cookbook sections built on it (src/math/biquad.cpp,
 *  bandpass.cpp, lowpassfilter.cpp, notch.cpp) against scipy
 *  (tests/reference/iir_filters.json).
 *
 *  Method: run a unit impulse through the OSM filter for impulseLength
 *  samples (40 time constants of the slowest pole, so the truncated tail is
 *  below e^-40), take its DTFT in double at the reference frequencies, and
 *  compare the complex response with the pre-warped bilinear transform of the
 *  analog prototype (scipy bilinear + freqz).
 *
 *  Tolerance per configuration, |H_osm - H_ref| <= tolerance (complex, linear):
 *  generate.py emulates OSM's float32 coefficients and recursion exactly and
 *  measures how far a correct float32 implementation lands from the double
 *  reference; tolerance = 2 x that deviation + 1e-6. The factor 2 leaves room
 *  for other rounding (fused multiply-add, x87, NEON); the deviation itself
 *  is the float32 precision limit of this filter structure, which is large
 *  for narrow low-frequency sections (e.g. BandPass 100 Hz Q5 at 96 kHz:
 *  1.2e-2) and tiny elsewhere (LowPass 10 kHz: 1e-7).
 */
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/bandpass.h"
#include "math/lowpassfilter.h"
#include "math/notch.h"

namespace {

// math::Filter has no virtual destructor, so deleting a Notch through a
// BiQuad pointer is undefined behaviour (ASan: new-delete-type-mismatch).
// make_shared stores a deleter for the concrete type, which avoids that
// without changing src/.
std::shared_ptr<math::BiQuad> make(const QString &kind, float f0, float q, unsigned fs)
{
    if (kind == "notch") {
        return std::make_shared<math::Notch>(f0, q, fs);
    }
    if (kind == "bandpass") {
        return std::make_shared<math::BandPass>(f0, q, fs);
    }
    if (kind == "lowpass") {
        return std::make_shared<math::LowPassFilter>(f0, q, fs);
    }
    return nullptr;
}

template <typename Filter>
void configureWithSetters(Filter &filter, float f0, float q, unsigned fs)
{
    filter.setFrequency(f0);
    filter.setQ(q);
    filter.setSampleRate(fs);
    filter.calculate();
}

} // namespace

class TestIirFilters : public QObject
{
    Q_OBJECT

private slots:
    void responseMatchesScipy_data();
    void responseMatchesScipy();
    void settersMatchConstructor();
    void settersNeedCalculate();
    void notchRejectsCentre();
};

void TestIirFilters::responseMatchesScipy_data()
{
    QTest::addColumn<int>("index");
    const auto ref = osmtest::loadReference("iir_filters.json");
    const auto configs = ref["configs"].toArray();
    for (int i = 0; i < configs.size(); ++i) {
        const auto c = configs[i].toObject();
        QTest::addRow("%s %g Hz Q%g @%d", qPrintable(c["kind"].toString()), c["frequency"].toDouble(),
                      c["q"].toDouble(), c["sampleRate"].toInt()) << i;
    }
}

void TestIirFilters::responseMatchesScipy()
{
    QFETCH(int, index);
    OSM_LOAD_REFERENCE(ref, "iir_filters.json");
    const auto c = ref["configs"].toArray()[index].toObject();
    const auto fs = static_cast<unsigned>(c["sampleRate"].toInt());
    auto filter = make(c["kind"].toString(), static_cast<float>(c["frequency"].toDouble()),
                       static_cast<float>(c["q"].toDouble()), fs);
    QVERIFY(filter);

    const int length = c["impulseLength"].toInt();
    std::vector<double> h(static_cast<size_t>(length));
    for (int n = 0; n < length; ++n) {
        h[static_cast<size_t>(n)] = (*filter)(n == 0 ? 1.f : 0.f);
    }

    const auto f = osmtest::toVector(c["frequencies"]);
    const auto re = osmtest::toVector(c["re"]);
    const auto im = osmtest::toVector(c["im"]);
    const double tolerance = c["tolerance"].toDouble();
    double worst = 0, worstF = 0;
    for (size_t i = 0; i < f.size(); ++i) {
        const auto got = osmtest::dtft(h, f[i], fs);
        const double err = std::abs(got - std::complex<double>(re[i], im[i]));
        if (err > worst) {
            worst = err;
            worstF = f[i];
        }
    }
    qInfo("max |dH| %.3g at %.1f Hz (tolerance %.3g, float32 model %.3g)", worst, worstF, tolerance,
          c["float32Deviation"].toDouble());
    QVERIFY2(worst <= tolerance, qPrintable(QString("|dH| = %1 at %2 Hz").arg(worst).arg(worstF)));
}

// The setters only store values; after calculate() the coefficients must be
// identical to the constructor's (same float expressions).
void TestIirFilters::settersMatchConstructor()
{
    math::BandPass bp(100.f, 5.f, 48000), bp2;
    math::LowPassFilter lp(200.f, 0.5f, 48000), lp2;
    math::Notch n(1000.f, 3.f, 48000), n2;
    configureWithSetters(bp2, 100.f, 5.f, 48000);
    configureWithSetters(lp2, 200.f, 0.5f, 48000);
    configureWithSetters(n2, 1000.f, 3.f, 48000);
    QCOMPARE(bp2.m_a, bp.m_a);
    QCOMPARE(bp2.m_b, bp.m_b);
    QCOMPARE(lp2.m_a, lp.m_a);
    QCOMPARE(lp2.m_b, lp.m_b);
    QCOMPARE(n2.m_a, n.m_a);
    QCOMPARE(n2.m_b, n.m_b);
}

// Characterisation: setFrequency/setQ/setSampleRate do not recompute the
// coefficients; callers must call calculate(). Pinned because a refactor
// that recalculates in setters would change when new settings take effect.
void TestIirFilters::settersNeedCalculate()
{
    math::LowPassFilter lp(200.f, 0.5f, 48000);
    const auto a = lp.m_a;
    const auto b = lp.m_b;
    lp.setFrequency(2000.f);
    lp.setQ(2.f);
    lp.setSampleRate(96000);
    QCOMPARE(lp.m_a, a);
    QCOMPARE(lp.m_b, b);
}

// Steady-state check independent of the reference: after the transient, a
// tone at the notch centre is attenuated by more than 60 dB. The analytic
// response is exactly 0; 60 dB is the float32 floor of this structure with
// margin (its float32 deviation at 1 kHz Q3 is 1.3e-5, i.e. -98 dB).
void TestIirFilters::notchRejectsCentre()
{
    const unsigned fs = 48000;
    math::Notch notch(1000.f, 3.f, fs);
    double inPower = 0, outPower = 0;
    for (int n = 0; n < 2 * int(fs); ++n) {
        const auto x = static_cast<float>(std::sin(2 * M_PI * 1000.0 * n / fs));
        const float y = notch(x);
        if (n >= int(fs)) {                   // skip 1 s of transient
            inPower += double(x) * x;
            outPower += double(y) * y;
        }
    }
    const double rejection = osmtest::db10(outPower / inPower);
    qInfo("rejection at centre: %.1f dB", rejection);
    QVERIFY2(rejection < -60, qPrintable(QString::number(rejection)));
}

QTEST_GUILESS_MAIN(TestIirFilters)
#include "tst_iirfilters.moc"
