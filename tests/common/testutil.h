/**
 *  OSM test helpers (header-only, test code only).
 *
 *  Nothing here is taken from src/: the spectral helpers are deliberately
 *  independent re-implementations in double precision, so a test never checks
 *  OSM's math against itself.
 */
#ifndef OSM_TESTUTIL_H
#define OSM_TESTUTIL_H

#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QtTest>

namespace osmtest {

// ---------------------------------------------------------------- platform

//! The app compiles separate NaN checks under WIN64 (see issue #138).
#if defined(WIN64)
constexpr bool kWin64CodePath = true;
#else
constexpr bool kWin64CodePath = false;
#endif

//! On ARM the app replaces SSE intrinsics with NEON (src/armmath.h).
#if defined(Q_PROCESSOR_ARM)
constexpr bool kArmSimd = true;
#else
constexpr bool kArmSimd = false;
#endif

// ------------------------------------------------------- expected failures
//
// Known bugs are marked with QEXPECT_FAIL only where they fail, so the suite
// stays green while the bug is open and turns red (XPASS) once it is fixed,
// prompting removal of the marker.

//! #138: Windows builds test for NaN with `x / 0.f`, which is true for NaN.
#if defined(WIN64)
#define OSM_EXPECT_FAIL_138(dataIndex) \
    QEXPECT_FAIL(dataIndex, "#138: WIN64 NaN check `x / 0.f` lets NaN through", Continue)
#else
#define OSM_EXPECT_FAIL_138(dataIndex) do {} while (false)
#endif

//! Bugs found while writing these tests that have no issue number yet.
//! Each one is described in tests/README.md under "Untracked findings".
#define OSM_EXPECT_FAIL_UNTRACKED(dataIndex, id) \
    QEXPECT_FAIL(dataIndex, "untracked " id ": see tests/README.md", Continue)

// ---------------------------------------------------------- reference data

inline QString referencePath(const QString &file)
{
    return QStringLiteral(OSM_TEST_REFERENCE_DIR) + QLatin1Char('/') + file;
}

//! Load tests/reference/<file>. Returns an empty object (and logs) on error.
inline QJsonObject loadReference(const QString &file)
{
    QFile f(referencePath(file));
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("cannot open reference file %s", qPrintable(f.fileName()));
        return {};
    }
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(f.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning("cannot parse %s: %s", qPrintable(f.fileName()), qPrintable(error.errorString()));
        return {};
    }
    return doc.object();
}

#define OSM_LOAD_REFERENCE(var, file)                                         \
    const QJsonObject var = osmtest::loadReference(QStringLiteral(file));     \
    QVERIFY2(!var.isEmpty(), "reference file " file " missing or invalid")

inline std::vector<double> toVector(const QJsonValue &value)
{
    std::vector<double> v;
    const auto array = value.toArray();
    v.reserve(static_cast<size_t>(array.size()));
    for (const auto &x : array) {
        v.push_back(x.toDouble(NAN));
    }
    return v;
}

// --------------------------------------------------------------- numerics

inline double db20(double linear)
{
    return 20.0 * std::log10(linear);
}

inline double db10(double power)
{
    return 10.0 * std::log10(power);
}

//! Deterministic, platform-independent PRNG (SplitMix64). std::*_distribution
//! output differs between standard libraries, so tests never use it.
struct Random {
    explicit Random(uint64_t seed) : m_state(seed) {}

    uint64_t next()
    {
        uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    //! uniform in [0, 1)
    double uniform()
    {
        return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
    }

    //! standard normal (Box-Muller)
    double gauss()
    {
        if (m_hasSpare) {
            m_hasSpare = false;
            return m_spare;
        }
        double u1 = 0.0;
        while (u1 <= 0.0) {
            u1 = uniform();
        }
        const double u2 = uniform();
        const double r = std::sqrt(-2.0 * std::log(u1));
        m_spare = r * std::sin(2.0 * M_PI * u2);
        m_hasSpare = true;
        return r * std::cos(2.0 * M_PI * u2);
    }

private:
    uint64_t m_state;
    double m_spare = 0.0;
    bool m_hasSpare = false;
};

//! DTFT of a real sequence at frequency f (Hz), standard e^{-jwn} kernel.
inline std::complex<double> dtft(const std::vector<double> &h, double f, double fs)
{
    const double w = 2.0 * M_PI * f / fs;
    // Recurrence for e^{-jwn} would accumulate error over long responses;
    // evaluate each term directly instead (h is at most a few 1e5 long).
    double re = 0.0, im = 0.0;
    for (size_t n = 0; n < h.size(); ++n) {
        const double a = w * static_cast<double>(n);
        re += h[n] * std::cos(a);
        im -= h[n] * std::sin(a);
    }
    return {re, im};
}

//! In-place radix-2 FFT, double precision, standard e^{-j} forward kernel,
//! no normalisation. Size must be a power of two.
inline void fft(std::vector<std::complex<double>> &x)
{
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(x[i], x[j]);
        }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double angle = -2.0 * M_PI / static_cast<double>(len);
        for (size_t i = 0; i < n; i += len) {
            for (size_t k = 0; k < len / 2; ++k) {
                const std::complex<double> w = std::polar(1.0, angle * static_cast<double>(k));
                const auto u = x[i + k];
                const auto v = x[i + k + len / 2] * w;
                x[i + k] = u + v;
                x[i + k + len / 2] = u - v;
            }
        }
    }
}

/**
 * Welch power spectral density estimate, Hann window, no overlap.
 * Returns one-sided PSD in units of (signal^2) per Hz for bins 0..n/2.
 * Normalised so that sum(psd) * fs / n equals the signal's mean square.
 */
inline std::vector<double> welchPsd(const std::vector<float> &x, size_t n, double fs)
{
    std::vector<double> window(n), psd(n / 2 + 1, 0.0);
    double windowPower = 0.0;
    for (size_t i = 0; i < n; ++i) {
        window[i] = 0.5 - 0.5 * std::cos(2.0 * M_PI * static_cast<double>(i) / static_cast<double>(n));
        windowPower += window[i] * window[i];
    }
    const size_t segments = x.size() / n;
    std::vector<std::complex<double>> buffer(n);
    for (size_t s = 0; s < segments; ++s) {
        for (size_t i = 0; i < n; ++i) {
            buffer[i] = x[s * n + i] * window[i];
        }
        fft(buffer);
        for (size_t k = 0; k <= n / 2; ++k) {
            double p = std::norm(buffer[k]);
            if (k != 0 && k != n / 2) {
                p *= 2.0;   // one-sided
            }
            psd[k] += p;
        }
    }
    const double scale = 1.0 / (static_cast<double>(segments) * windowPower * fs);
    for (auto &p : psd) {
        p *= scale;
    }
    return psd;
}

} // namespace osmtest

#endif // OSM_TESTUTIL_H
