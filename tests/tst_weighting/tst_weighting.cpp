/**
 *  Frequency weighting (src/math/weighting.cpp), tests/reference/weighting.json.
 *
 *  OSM's response is measured from its impulse response (2^15 samples below
 *  60 kHz, 2^16 above; the slowest pole, 20.6 Hz, decays by > e^-80 within
 *  that) via a double-precision DTFT at the 34 exact base-10 third-octave
 *  frequencies 1000 * 10^(n/10), n = -20..13 (10 Hz .. 20 kHz).
 *
 *  conformance: deviation from the published design goals (IEC 61672-1:2013
 *  Table 3 for A and C, Z = 0 dB; IEC 60651 for B, which IEC 61672 dropped)
 *  must lie within the IEC 61672-1 class 1 acceptance limits at each
 *  frequency. Those limits are the standard's own pass/fail criterion. They
 *  are applied to B as well, as the closest current criterion (IEC 60651
 *  type 1 tolerances are similar but not identical). The class 1 limits were
 *  transcribed without access to the standard (see class1Note in the
 *  reference); the A/C tables were cross-checked against an independent
 *  transcription and against the closed forms.
 *
 *  characterization: OSM's response compared with a double-precision model
 *  of OSM's own discretisation (generate.py: osm_weighting_sections). This
 *  pins current behaviour, including its deviations from the standard, so a
 *  refactor cannot change readings unnoticed. Tolerance per curve and rate:
 *  2 x the deviation of an exact float32 emulation + 0.001 dB (reference
 *  toleranceDb, 0.004 .. 0.011 dB).
 */
#include <cmath>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "math/weighting.h"

namespace {

Weighting::Curve curveFromName(const QString &name)
{
    if (name == "A") return Weighting::A;
    if (name == "B") return Weighting::B;
    if (name == "C") return Weighting::C;
    return Weighting::Z;
}

std::vector<double> responseDb(Weighting::Curve curve, unsigned int fs, const std::vector<double> &frequencies)
{
    Weighting weighting(curve, fs);
    const int length = fs < 60000 ? (1 << 15) : (1 << 16);
    std::vector<double> h(static_cast<size_t>(length));
    for (int n = 0; n < length; ++n) {
        h[static_cast<size_t>(n)] = weighting(n == 0 ? 1.f : 0.f);
    }
    std::vector<double> db;
    db.reserve(frequencies.size());
    for (double f : frequencies) {
        db.push_back(osmtest::db20(std::abs(osmtest::dtft(h, f, fs))));
    }
    return db;
}

} // namespace

class TestWeighting : public QObject
{
    Q_OBJECT

private slots:
    void conformance_data();
    void conformance();
    void characterization_data();
    void characterization();
    void zIsIdentity();
    void kIsNotImplemented();
    void curveNames();
};

void TestWeighting::conformance_data()
{
    QTest::addColumn<QString>("curve");
    QTest::addColumn<unsigned int>("sampleRate");
    for (unsigned int fs : {44100u, 48000u, 96000u}) {
        for (const char *curve : {"A", "B", "C", "Z"}) {
            QTest::addRow("%s @%u", curve, fs) << QString(curve) << fs;
        }
    }
}

void TestWeighting::conformance()
{
    QFETCH(QString, curve);
    QFETCH(unsigned int, sampleRate);
    OSM_LOAD_REFERENCE(ref, "weighting.json");
    const auto frequencies = osmtest::toVector(ref["exact"]);
    const auto nominal = osmtest::toVector(ref["nominal"]);
    const auto table = osmtest::toVector(ref["tables"].toObject()[curve]);
    const auto upper = osmtest::toVector(ref["class1Upper"]);
    const auto lower = osmtest::toVector(ref["class1Lower"]);   // NaN = no lower limit

    const auto db = responseDb(curveFromName(curve), sampleRate, frequencies);
    QStringList violations;
    double worst = 0, worstDev = 0, worstF = 0;
    for (size_t i = 0; i < frequencies.size(); ++i) {
        const double dev = db[i] - table[i];
        if (std::abs(dev) > worst) {
            worst = std::abs(dev);
            worstDev = dev;
            worstF = nominal[i];
        }
        const bool tooHigh = dev > upper[i];
        const bool tooLow = !std::isnan(lower[i]) && dev < lower[i];
        if (tooHigh || tooLow) {
            violations << QString("%1 Hz: %2 dB (limits %3 .. %4)")
                       .arg(nominal[i]).arg(dev, 0, 'f', 2)
                       .arg(std::isnan(lower[i]) ? QString("-inf") : QString::number(lower[i]))
                       .arg(upper[i]);
        }
    }
    qInfo("largest deviation %+.3f dB at %g Hz; 1 kHz deviation %+.3f dB", worstDev, worstF, db[20] - table[20]);
    for (const auto &v : violations) {
        qInfo("  outside class 1: %s", qPrintable(v));
    }

    OSM_EXPECT_FAIL_UNTRACKED("B @96000", "U2");
    OSM_EXPECT_FAIL_UNTRACKED("C @96000", "U2");
    QVERIFY2(violations.isEmpty(), qPrintable(violations.join("; ")));
}

void TestWeighting::characterization_data()
{
    QTest::addColumn<QString>("curve");
    QTest::addColumn<unsigned int>("sampleRate");
    for (unsigned int fs : {44100u, 48000u, 96000u}) {
        for (const char *curve : {"A", "B", "C"}) {
            QTest::addRow("%s @%u", curve, fs) << QString(curve) << fs;
        }
    }
}

void TestWeighting::characterization()
{
    QFETCH(QString, curve);
    QFETCH(unsigned int, sampleRate);
    OSM_LOAD_REFERENCE(ref, "weighting.json");
    const auto c = ref["characterization"].toObject()[QString::number(sampleRate)].toObject()[curve].toObject();
    const auto frequencies = osmtest::toVector(c["frequencies"]);
    const auto expect = osmtest::toVector(c["dB"]);
    const double tolerance = c["toleranceDb"].toDouble();

    const auto db = responseDb(curveFromName(curve), sampleRate, frequencies);
    double worst = 0, worstF = 0;
    for (size_t i = 0; i < frequencies.size(); ++i) {
        const double err = std::abs(db[i] - expect[i]);
        if (err > worst) {
            worst = err;
            worstF = frequencies[i];
        }
    }
    qInfo("max |error| %.4f dB at %.1f Hz (tolerance %.4f dB)", worst, worstF, tolerance);
    QVERIFY2(worst <= tolerance, qPrintable(QString("%1 dB at %2 Hz").arg(worst).arg(worstF)));
}

// Z is a pass-through with unit gain: output is bit-identical to input.
void TestWeighting::zIsIdentity()
{
    for (unsigned int fs : {44100u, 48000u, 96000u}) {
        Weighting z(Weighting::Z, fs);
        osmtest::Random random(fs);
        for (int i = 0; i < 1000; ++i) {
            const auto x = static_cast<float>(random.gauss());
            QCOMPARE(z(x), x);
        }
    }
}

void TestWeighting::kIsNotImplemented()
{
    QSKIP("K weighting is not implemented: Weighting::operator() passes K through "
          "unchanged (\"TODO\"), and K is not offered in the UI (allCurves and "
          "m_curveMap leave it out), so there is nothing to compare with a table.");
}

// Names are saved in project files and shown in the UI.
void TestWeighting::curveNames()
{
    QCOMPARE(Weighting::curveName(Weighting::A), QString("A"));
    QCOMPARE(Weighting::curveName(Weighting::B), QString("B"));
    QCOMPARE(Weighting::curveName(Weighting::C), QString("C"));
    QCOMPARE(Weighting::curveName(Weighting::Z), QString("Z"));
    QCOMPARE(Weighting::curveByName("C"), Weighting::C);
    QCOMPARE(Weighting::availableCurves().toStringList(), QStringList({"A", "B", "C", "Z"}));
}

QTEST_GUILESS_MAIN(TestWeighting)
#include "tst_weighting.moc"
