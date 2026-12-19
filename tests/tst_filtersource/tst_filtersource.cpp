/**
 *  FilterSource (src/source/filtersource.cpp): analog filter responses
 *  evaluated at the FFT bin frequencies, against scipy
 *  (tests/reference/filtersource.json; see generate.py for each prototype).
 *
 *  Setup: 48 kHz, FFT14 (N = 16384, bins f_i = i * fs / N), compared at 76
 *  log-spaced bins from 2.9 Hz to 24 kHz.
 *
 *  Tolerances:
 *    response:  |H| relative 1e-4 and phase 1e-4 rad. A float32 evaluation
 *               of these products and ratios is good to a few ulp per factor
 *               (~1e-6 relative for up to 10 factors); 1e-4 leaves margin for
 *               libm differences while catching any formula change (wrong Q,
 *               order or normalisation moves results by >= 1e-3).
 *               Bins with |H_ref| < 1e-15 (-300 dB) are skipped: FilterSource
 *               computes |H| as sqrtf(re^2 + im^2) in float, which loses
 *               accuracy once |H|^2 leaves float's normal range
 *               (|H| < 1.1e-19), and -300 dB is far below anything plotted.
 *    finite:    every bin must have a finite magnitude (the plot, averaging
 *               and the inverse FFT all consume it).
 *    impulse:   1e-4 absolute (peak ~0.06); the float32 inverse FFT of 16384
 *               bins is good to ~1e-6.
 */
#include <cmath>
#include <complex>

#include <QtTest>

#include "testutil.h"
#include "source/filtersource.h"

namespace {

constexpr unsigned int kFs = 48000;
constexpr double kRelTol = 1e-4;
constexpr double kPhaseTol = 1e-4;
constexpr double kFloor = 1e-15;

void configure(FilterSource &filter, const QJsonObject &c)
{
    filter.setSampleRate(kFs);
    filter.setMode(Meta::Measurement::FFT14);
    filter.setType(static_cast<Meta::Filter::Type>(c["typeId"].toInt()));
    filter.setOrder(static_cast<unsigned int>(c["order"].toInt()));
    filter.setCornerFrequency(static_cast<float>(c["cornerFrequency"].toDouble()));
    filter.setQ(static_cast<float>(c["q"].toDouble()));
    filter.setGain(static_cast<float>(c["gain"].toDouble()));
}

QString rowName(const QJsonObject &c)
{
    QString name = QString("%1 n%2 %3Hz").arg(c["type"].toString()).arg(c["order"].toInt())
                   .arg(c["cornerFrequency"].toDouble());
    if (c["q"].toDouble() != 1 / std::sqrt(2.0) && std::abs(c["q"].toDouble() - 0.707106781187) > 1e-9) {
        name += QString(" Q%1").arg(c["q"].toDouble());
    }
    if (c["gain"].toDouble() != 0) {
        name += QString(" %1dB").arg(c["gain"].toDouble());
    }
    return name;
}

//! Rows hit by #124: Complex::operator/ squares the divisor in float, which
//! overflows (|denominator|^2 > FLT_MAX) once (f / fc)^order exceeds
//! ~1.8e19. Within the 24 kHz test range that is fc = 40 Hz, order >= 7
//! (600^7 = 2.8e19). For the high-pass the numerator overflows too and the
//! passband becomes NaN (the reported symptom: no response above ~3.4 kHz
//! at 40 Hz, order 10). For the low-pass the same overflow returns 0 where
//! the true response is below -386 dB, which no comparison here can see.
//! The rule is computed from the cause, not from observed failures, so the
//! marker cannot silently cover an unrelated failure in another row.
bool overflows124(const QJsonObject &c)
{
    const double wMax = 24000.0 / c["cornerFrequency"].toDouble();
    return c["type"].toString() == "ButterworthHPF"
           && c["order"].toInt() * std::log10(wMax) > std::log10(1.8e19);
}

//! Untracked U7: Bessel order 2 uses a frequency normalisation of 4/3
//! instead of 1.36165 (the -3 dB-at-fc constant; orders 3..6 are right).
bool bessel2(const QJsonObject &c)
{
    return c["type"].toString().startsWith("Bessel") && c["order"].toInt() == 2;
}

} // namespace

class TestFilterSource : public QObject
{
    Q_OBJECT

private slots:
    void responseMatchesScipy_data();
    void responseMatchesScipy();
    void magnitudeIsFinite_data();
    void magnitudeIsFinite();
    void binFrequencies();
    void impulseResponse();
};

void TestFilterSource::responseMatchesScipy_data()
{
    QTest::addColumn<int>("index");
    const auto ref = osmtest::loadReference("filtersource.json");
    const auto configs = ref["configs"].toArray();
    for (int i = 0; i < configs.size(); ++i) {
        QTest::newRow(qPrintable(rowName(configs[i].toObject()))) << i;
    }
}

void TestFilterSource::responseMatchesScipy()
{
    QFETCH(int, index);
    OSM_LOAD_REFERENCE(ref, "filtersource.json");
    const auto c = ref["configs"].toArray()[index].toObject();
    const auto bins = osmtest::toVector(ref["binIndices"]);
    const auto re = osmtest::toVector(c["re"]);
    const auto im = osmtest::toVector(c["im"]);

    FilterSource filter;
    configure(filter, c);
    QCOMPARE(filter.frequencyDomainSize(), 8192u);

    QStringList failures;
    double worstMag = 0, worstPhase = 0;
    int compared = 0;
    for (size_t b = 0; b < bins.size(); ++b) {
        const auto i = static_cast<unsigned int>(bins[b]);
        const std::complex<double> expect(re[b], im[b]);
        if (std::abs(expect) < kFloor) {
            continue;
        }
        ++compared;
        const double mag = filter.module(i);
        const Complex p = filter.phase(i);
        const double phase = std::atan2(double(p.imag), double(p.real));
        const double magErr = std::abs(mag / std::abs(expect) - 1);
        const double phaseErr = std::abs(std::remainder(phase - std::arg(expect), 2 * M_PI));
        if (!(magErr <= kRelTol) || !(phaseErr <= kPhaseTol)) {
            if (failures.size() < 5) {
                failures << QString("%1 Hz: |H| %2 vs %3, phase %4 vs %5")
                         .arg(filter.frequency(i)).arg(mag, 0, 'g', 7).arg(std::abs(expect), 0, 'g', 7)
                         .arg(phase, 0, 'g', 6).arg(std::arg(expect), 0, 'g', 6);
            } else if (failures.size() == 5) {
                failures << "...";
            }
        }
        if (std::isfinite(magErr)) {
            worstMag = std::max(worstMag, magErr);
        }
        if (std::isfinite(phaseErr)) {
            worstPhase = std::max(worstPhase, phaseErr);
        }
    }
    qInfo("%d bins compared; max finite errors: |H| %.3g relative, phase %.3g rad", compared, worstMag, worstPhase);

    if (overflows124(c)) {
        QEXPECT_FAIL("", "#124: float overflow in Complex::operator/ for high-order Butterworth", Continue);
    } else if (bessel2(c)) {
        OSM_EXPECT_FAIL_UNTRACKED("", "U7");
    }
    QVERIFY2(failures.isEmpty(), qPrintable(failures.join("; ")));
}

void TestFilterSource::magnitudeIsFinite_data()
{
    responseMatchesScipy_data();
}

// Every bin's magnitude must be a finite number: the plot, averaging,
// Union sources and the inverse FFT all consume it. (Stop bands may
// legitimately read 0. The phase is not checked here: it is NaN wherever
// |H| is 0 or so small that |H|^2 underflows, e.g. at DC for every
// high-pass; see the report.)
void TestFilterSource::magnitudeIsFinite()
{
    QFETCH(int, index);
    OSM_LOAD_REFERENCE(ref, "filtersource.json");
    const auto c = ref["configs"].toArray()[index].toObject();
    FilterSource filter;
    configure(filter, c);

    int bad = 0;
    float firstBad = -1;
    for (unsigned int i = 0; i < filter.frequencyDomainSize(); ++i) {
        if (!std::isfinite(filter.module(i))) {
            if (bad++ == 0) {
                firstBad = filter.frequency(i);
            }
        }
    }
    if (bad) {
        qInfo("%d of %u bins not finite, from %.1f Hz", bad, filter.frequencyDomainSize(), double(firstBad));
    }
    if (overflows124(c)) {
        QEXPECT_FAIL("", "#124: float overflow in Complex::operator/ for high-order Butterworth", Continue);
    } else if (c["type"].toString() == "BesselHPF") {
        // Bessel() maps s -> 1/s for the high-pass, which divides by zero at
        // 0 Hz (bin 0) and gives NaN where the response is 0.
        OSM_EXPECT_FAIL_UNTRACKED("", "U9");
    }
    QVERIFY2(bad == 0, qPrintable(QString("%1 bins not finite from %2 Hz").arg(bad).arg(firstBad)));
}

// Bin i is at i * fs / N (exact in float for 48 kHz and N = 16384).
void TestFilterSource::binFrequencies()
{
    FilterSource filter;
    filter.setSampleRate(kFs);
    filter.setMode(Meta::Measurement::FFT14);
    for (unsigned int i : {0u, 1u, 1000u, 8191u}) {
        QCOMPARE(filter.frequency(i), static_cast<float>(i * double(kFs) / 16384));
    }
}

// Impulse response (inverse FFT of H over all bins), Butterworth LPF order 4
// at 1 kHz, against numpy irfft of the exact H. OSM fills the negative
// frequencies at index N - i - 1 instead of N - i, i.e. shifted by one bin,
// which leaves an error of the order of the bin-to-bin change of H
// (measured ~1e-3 of the peak here). Untracked U8.
void TestFilterSource::impulseResponse()
{
    OSM_LOAD_REFERENCE(ref, "filtersource.json");
    const auto imp = ref["impulse"].toObject();
    FilterSource filter;
    configure(filter, imp);
    QCOMPARE(filter.timeDomainSize(), 16384u);

    const auto expect = osmtest::toVector(imp["values"]);
    const int first = imp["first"].toInt();
    const double tolerance = imp["tolerance"].toDouble();
    const int n0 = static_cast<int>(filter.timeDomainSize() / 2) - 1;     // index of t = 0
    double worst = 0;
    int worstN = 0;
    for (size_t k = 0; k < expect.size(); ++k) {
        const int n = first + static_cast<int>(k);
        const auto j = static_cast<unsigned int>(n0 + n);
        const double t = filter.impulseTime(j);
        QVERIFY2(std::abs(t - n * 1000.0 / kFs) <= 1e-6 * std::max(1.0, std::abs(t)),
                 qPrintable(QString("index %1: time %2 ms, expected %3 ms").arg(j).arg(t).arg(n * 1000.0 / kFs)));
        const double err = std::abs(filter.impulseValue(j) - expect[k]);
        if (err > worst) {
            worst = err;
            worstN = n;
        }
    }
    qInfo("max |error| %.3g at n = %d (tolerance %.0e, peak %.4f)", worst, worstN, tolerance,
          *std::max_element(expect.begin(), expect.end()));
    OSM_EXPECT_FAIL_UNTRACKED("", "U8");
    QVERIFY2(worst <= tolerance, qPrintable(QString("max |error| %1 at n = %2").arg(worst).arg(worstN)));
}

QTEST_GUILESS_MAIN(TestFilterSource)
#include "tst_filtersource.moc"
