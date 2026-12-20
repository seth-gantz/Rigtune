// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The simulated interface (audio/plugins/simulated, PLAN §2.2): a test
 *  signal with a known answer, for the tests, the chart gallery and
 *  --benchmark.
 *
 *  The first group checks SimulatedSignal alone, without threads: it is
 *  deterministic, the reference is pink noise at its stated level, and each
 *  mic is the reference delayed, filtered and scaled, plus independent
 *  noise at its stated level.
 *
 *  The second group runs the real engine on it (engine::Context,
 *  Measurement, in real time): the delay finder finds each mic's delay, the
 *  transfer function is the mic's filter, and the coherence follows the
 *  noise. These take a few seconds each.
 */
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <functional>
#include <memory>
#include <vector>

#include <QtTest>

#include "testutil.h"
#include "abstract/source.h"
#include "analysis/bands.h"
#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "source/measurement.h"

using audio::SimulatedPlugin;
using audio::SimulatedSignal;
using Biquad = SimulatedSignal::Biquad;
using Mic = SimulatedSignal::Mic;

namespace {

constexpr unsigned int RATE = 48000;

// Interleaved samples, split into channels.
std::vector<std::vector<float>> run(SimulatedSignal &signal, std::size_t frames)
{
    const auto channels = signal.channelCount();
    std::vector<float> interleaved(frames * channels);
    signal.generate(interleaved.data(), frames);
    std::vector<std::vector<float>> result(channels, std::vector<float>(frames));
    for (std::size_t f = 0; f < frames; ++f) {
        for (unsigned int c = 0; c < channels; ++c) {
            result[c][f] = interleaved[f * channels + c];
        }
    }
    return result;
}

double rms(const std::vector<float> &x)
{
    double sum = 0;
    for (auto v : x) {
        sum += double(v) * v;
    }
    return std::sqrt(sum / double(x.size()));
}

double correlation(const std::vector<float> &x, const std::vector<float> &y)
{
    double xy = 0, xx = 0, yy = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        xy += double(x[i]) * y[i];
        xx += double(x[i]) * x[i];
        yy += double(y[i]) * y[i];
    }
    return xy / std::sqrt(xx * yy);
}

// The mic's filter in direct form I (the simulator uses transposed direct
// form II), then the gain.
std::vector<double> filtered(const Mic &mic, const std::vector<double> &x)
{
    std::vector<double> y = x;
    for (const auto &c : mic.filter) {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto &v : y) {
            const double in = v;
            v = c.b0 * in + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
            x2 = x1;
            x1 = in;
            y2 = y1;
            y1 = v;
        }
    }
    for (auto &v : y) {
        v *= mic.gain;
    }
    return y;
}

std::vector<double> impulseResponse(const Mic &mic, std::size_t length)
{
    std::vector<double> impulse(length, 0.0);
    impulse[0] = 1;
    return filtered(mic, impulse);
}

// Every bin a band of `ppo` holds, from the band iteration the plots use.
class Bins : public Chart::FrequencyBasedSeriesHelper
{
public:
    explicit Bins(Shared::Source source) : m_source(std::move(source)) {}

    struct Band {
        float start, end;
        std::vector<unsigned int> bins;
    };

    std::vector<Band> bands(unsigned int ppo)
    {
        std::vector<Band> result;
        std::vector<unsigned int> pending;
        iterate(ppo, [&](const unsigned int &i) {
            pending.push_back(i);
        }, [&](const float &start, const float &end, const unsigned int &) {
            result.push_back({start, end, pending});
            pending.clear();
        });
        return result;
    }

protected:
    const Shared::Source &source() const override
    {
        return m_source;
    }

private:
    Shared::Source m_source;
};


// Counts a Measurement's transforms: it emits readyRead from its timer
// thread after each. The tests wait for the engine's progress rather than
// for wall time, because in a sanitizer build a transform can take longer
// than its 80 ms period.
class Transforms
{
public:
    explicit Transforms(const std::shared_ptr<Measurement> &measurement)
        : m_count(std::make_shared<std::atomic<int>>(0))
    {
        auto count = m_count;
        QObject::connect(measurement.get(), &Abstract::Source::readyRead, measurement.get(), [count]() {
            ++*count;
        }, Qt::DirectConnection);
    }

    int count() const
    {
        return *m_count;
    }

private:
    std::shared_ptr<std::atomic<int>> m_count;
};

// Waits until every measurement has done `transforms` transforms, or
// `done` returns true. At most 3 minutes, for the slowest sanitizer build.
bool waitFor(const std::vector<Transforms> &counters, int transforms,
             const std::function<bool()> &done = {})
{
    return QTest::qWaitFor([&]() {
        if (done && done()) {
            return true;
        }
        return std::all_of(counters.begin(), counters.end(), [transforms](const Transforms & t) {
            return t.count() >= transforms;
        });
    }, 180000);
}

struct Measured {
    std::shared_ptr<Measurement> measurement;
    Transforms transforms;
};

// A Measurement of mic `channel` (1-based) against the reference, on the
// simulated interface of `context`. A new Measurement opens the default
// input at once, which is the simulated device when the machine has none,
// so it is configured while inactive: the audio thread reads the channels.
Measured measure(engine::Context &context, unsigned int channel, int delay = 0)
{
    auto measurement = context.createMeasurement();
    measurement->setActive(false);
    measurement->setReferenceChanel(0);
    measurement->setDataChanel(static_cast<int>(channel));
    measurement->setDelay(delay);
    measurement->setDeviceId(SimulatedPlugin::DEVICE_ID);
    Transforms transforms(measurement);
    measurement->setActive(true);
    return {measurement, transforms};
}

// The statistical checks assume the engine ran in real time: a transform
// every 80 ms, each on 80 ms of new input. A sanitizer build may not keep
// up, which changes how many independent frames each average holds.
bool ranInRealTime(const SimulatedPlugin &plugin, qint64 elapsedMs, int transforms, QString *why)
{
    const auto expected = transforms * qint64(Measurement::TIMER_INTERVAL);
    if (plugin.stalls() > 0) {
        *why = QString("the simulated interface fell behind %1 time(s)").arg(plugin.stalls());
        return false;
    }
    if (elapsedMs > expected * 5 / 4) {
        *why = QString("%1 transforms took %2 ms, not %3").arg(transforms).arg(elapsedMs).arg(expected);
        return false;
    }
    return true;
}

// Measurement writes its estimate under its data lock.
long estimated(const std::shared_ptr<Measurement> &measurement)
{
    measurement->lock();
    const auto value = measurement->estimated();
    measurement->unlock();
    return value;
}

} // namespace

class TestSimulated : public QObject
{
    Q_OBJECT

private slots:
    void sameSeedSameSamplesInAnyBlocks();
    void referenceIsPinkAtItsLevel();
    void designsMeetTheirSpecifications();
    void responseIsTheFiltersResponse();
    void micIsTheFilteredDelayedReference();
    void noiseIsIndependentAtItsLevel();
    void deviceHasTheReferenceAndTheMics();

    void measurementFindsEachDelay();
    void transferFunctionIsTheMicsResponse();
    void coherenceFollowsTheNoise();
};

// Same seed, same samples, however the frames are split into blocks
// (the plugin writes 256 at a time; a test may ask for any number).
// Exact: the same operations in the same order.
void TestSimulated::sameSeedSameSamplesInAnyBlocks()
{
    const auto mics = SimulatedSignal::defaultMics(RATE);
    SimulatedSignal whole(mics, 7), pieces(mics, 7), other(mics, 8);
    const std::size_t frames = 10000;
    const auto channels = whole.channelCount();

    std::vector<float> a(frames * channels), b(frames * channels), c(frames * channels);
    whole.generate(a.data(), frames);
    std::size_t done = 0;
    for (std::size_t block : {1u, 7u, 256u, 1000u, 3u}) {
        for (int repeat = 0; repeat < 3 && done + block <= frames; ++repeat) {
            pieces.generate(b.data() + done * channels, block);
            done += block;
        }
    }
    pieces.generate(b.data() + done * channels, frames - done);
    QVERIFY(a == b);

    other.generate(c.data(), frames);
    QVERIFY(a != c);
}

// The reference: pink noise at REFERENCE_RMS (-20 dBFS).
//
// Level, over 10 s: the RMS of a stationary Gaussian process estimated
// from N samples has a relative variance of 2 * sum(rho^2) / N for the
// variance, where rho is its autocorrelation. For this pink filter
// sum(rho^2) = 96.0 (two-sided, from its impulse response), so at
// N = 480000 the RMS has a standard deviation of 0.086 dB. Tolerance
// 0.35 dB, 4 sigma. (The white input is uniform, not Gaussian, which only
// lowers the variance.)
//
// Slope: the filter's own response falls 9.95 dB from 100 Hz to 1 kHz and
// 10.03 dB from 1 kHz to 10 kHz at 48 kHz. Welch estimate with 4096-point
// segments, no overlap: 117 segments, 9.2 % per bin; an octave band holds
// at least 6 bins (fewer independent ones under the Hann window, about 4),
// so a band level has sigma 0.2 dB and a difference of two 0.28 dB.
// Tolerance 1 dB per decade, 3.5 sigma.
void TestSimulated::referenceIsPinkAtItsLevel()
{
    SimulatedSignal signal({}, 1);
    const auto x = run(signal, 10 * RATE)[0];

    const double level = osmtest::db20(rms(x) / SimulatedSignal::REFERENCE_RMS);
    QVERIFY2(std::abs(level) <= 0.35, qPrintable(QString("reference reads %1 dB re 0.1").arg(level)));

    const std::size_t n = 4096;
    const auto psd = osmtest::welchPsd(x, n, RATE);
    auto octave = [&](double centre) {
        double sum = 0;
        int count = 0;
        for (std::size_t k = 1; k < psd.size(); ++k) {
            const double f = double(k) * RATE / n;
            if (f >= centre / std::sqrt(2.0) && f < centre * std::sqrt(2.0)) {
                sum += psd[k];
                ++count;
            }
        }
        return osmtest::db10(sum / count);
    };
    const double low = octave(100), mid = octave(1000), high = octave(10000);
    QVERIFY2(std::abs((mid - low) - -9.95) <= 1.0, qPrintable(QString("100 Hz to 1 kHz: %1 dB").arg(mid - low)));
    QVERIFY2(std::abs((high - mid) - -10.03) <= 1.0, qPrintable(QString("1 to 10 kHz: %1 dB").arg(high - mid)));
}

// The cookbook designs: a peaking filter has its gain at its frequency and
// 0 dB at DC; a low-pass and a high-pass with Q = 1/sqrt(2) are 3.01 dB
// down at their corner (the response there is Q) and pass DC and Nyquist
// respectively. Tolerance 1e-9 dB: double rounding of a closed form.
void TestSimulated::designsMeetTheirSpecifications()
{
    const double q = 1 / std::sqrt(2.0);
    auto db = [](const Biquad &b, double f) {
        return osmtest::db20(std::abs(b.response(f, RATE)));
    };
    const double eps = 1e-9;

    for (double gain : {-4.0, 4.0, 6.0}) {
        const auto peaking = Biquad::peaking(RATE, 1000, 1.4, gain);
        QVERIFY(std::abs(db(peaking, 1000) - gain) <= eps);
        QVERIFY(std::abs(db(peaking, 0)) <= eps);
    }
    for (double f : {80.0, 6000.0}) {
        const auto lowPass = Biquad::lowPass(RATE, f, q);
        const auto highPass = Biquad::highPass(RATE, f, q);
        QVERIFY(std::abs(db(lowPass, f) - osmtest::db20(q)) <= eps);
        QVERIFY(std::abs(db(highPass, f) - osmtest::db20(q)) <= eps);
        QVERIFY(std::abs(db(lowPass, 0)) <= eps);
        QVERIFY(std::abs(db(highPass, RATE / 2.0)) <= eps);
    }
}

// Mic::response() (gain times the biquads' closed forms) is the response
// of the filter the samples go through: the DTFT of its impulse response,
// computed in direct form I by this test. 32768 samples: the slowest pole
// (the 80 Hz high-pass) decays to e^-240 by then. Tolerance 1e-9 relative:
// double rounding in a 32768-term sum.
void TestSimulated::responseIsTheFiltersResponse()
{
    for (const auto &mic : SimulatedSignal::defaultMics(RATE)) {
        const auto h = impulseResponse(mic, 32768);
        for (double f : {31.5, 80.0, 200.0, 1000.0, 3000.0, 6000.0, 16000.0}) {
            const auto expected = osmtest::dtft(h, f, RATE);
            const auto actual = mic.response(f, RATE);
            QVERIFY2(std::abs(actual - expected) <= 1e-9 * std::abs(expected),
                     qPrintable(QString("%1 at %2 Hz").arg(mic.name).arg(f)));
        }
    }
}

// Without noise, mic k is the reference delayed by its delay, filtered and
// scaled. The test filters the float reference it is given (the simulator
// filters the double before rounding), so the two differ by the reference's
// rounding (2^-24 * |x| at most) passed through the filter (at most
// ||h||_1 times), plus the output's rounding. Tolerance twice that bound,
// with |x| <= max|reference|. A delay off by one sample would differ by
// about the RMS of the sample-to-sample change, ~1e-2.
void TestSimulated::micIsTheFilteredDelayedReference()
{
    auto mics = SimulatedSignal::defaultMics(RATE);
    for (auto &mic : mics) {
        mic.noise = 0;
    }
    SimulatedSignal signal(mics, 3);
    const std::size_t frames = 20000;
    const auto channels = run(signal, frames);

    std::vector<double> reference(channels[0].begin(), channels[0].end());
    double peak = 0;
    for (auto v : reference) {
        peak = std::max(peak, std::abs(v));
    }

    for (std::size_t k = 0; k < mics.size(); ++k) {
        const auto &mic = mics[k];
        std::vector<double> delayed(frames, 0.0);
        for (std::size_t i = mic.delay; i < frames; ++i) {
            delayed[i] = reference[i - mic.delay];
        }
        const auto expected = filtered(mic, delayed);

        double l1 = 0;
        for (auto v : impulseResponse(mic, 32768)) {
            l1 += std::abs(v);
        }
        const double tolerance = 2 * (l1 + 1) * std::ldexp(peak, -24);

        double worst = 0;
        for (std::size_t i = 0; i < frames; ++i) {
            worst = std::max(worst, std::abs(channels[k + 1][i] - expected[i]));
        }
        QVERIFY2(worst <= tolerance, qPrintable(QString("%1: %2 > %3").arg(mic.name).arg(worst).arg(tolerance)));
        QVERIFY(mic.delay > 0);
        QCOMPARE(channels[k + 1][mic.delay - 1], 0.f);    // nothing before the delay
    }
}

// A mic's noise has its stated level and is independent of the reference
// and of the other mics' noise. Level: tolerance 0.35 dB as for the
// reference (the noise is the same pink process, 10 s). Independence: the
// correlation coefficient of two independent processes with the same
// autocorrelation has variance sum(rho^2) / N = 96.0 / 480000, sigma 0.014;
// tolerance 0.06, 4 sigma.
void TestSimulated::noiseIsIndependentAtItsLevel()
{
    std::vector<Mic> mics(2);
    mics[0] = {"a", 0, 0, 0.5, {}};
    mics[1] = {"b", 0, 0, 0.25, {}};
    SimulatedSignal signal(mics, 5);
    const auto x = run(signal, 10 * RATE);

    for (std::size_t k = 0; k < mics.size(); ++k) {
        const double level = osmtest::db20(rms(x[k + 1]) / (mics[k].noise * SimulatedSignal::REFERENCE_RMS));
        QVERIFY2(std::abs(level) <= 0.35, qPrintable(QString("noise %1 reads %2 dB off").arg(k).arg(level)));
    }
    QVERIFY(std::abs(correlation(x[0], x[1])) <= 0.06);
    QVERIFY(std::abs(correlation(x[0], x[2])) <= 0.06);
    QVERIFY(std::abs(correlation(x[1], x[2])) <= 0.06);
}

// The plugin's device, and the client lists it once it is added.
void TestSimulated::deviceHasTheReferenceAndTheMics()
{
    auto plugin = QSharedPointer<SimulatedPlugin>::create();
    const auto list = plugin->getDeviceInfoList();
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].id(), QString(SimulatedPlugin::DEVICE_ID));
    QCOMPARE(list[0].inputChannels(),
             QStringList({"Reference", "Mic 1", "Mic 2", "Mic 3", "Mic 4"}));
    QVERIFY(list[0].outputChannels().isEmpty());
    QCOMPARE(plugin->deviceFormat(SimulatedPlugin::DEVICE_ID, audio::Plugin::Input).sampleRate, RATE);
    QCOMPARE(plugin->deviceFormat(SimulatedPlugin::DEVICE_ID, audio::Plugin::Input).channelCount, 5u);
    QVERIFY(!plugin->deviceFormat(SimulatedPlugin::DEVICE_ID, audio::Plugin::Output).isValid());

    engine::Context context;
    QVERIFY(!context.audio().isDevicePresent(SimulatedPlugin::DEVICE_ID));
    context.audio().addPlugin(plugin);
    QVERIFY(context.audio().isDevicePresent(SimulatedPlugin::DEVICE_ID));
    QCOMPARE(context.audio().deviceInputFormat(SimulatedPlugin::DEVICE_ID).channelCount, 5u);
}

// The engine's delay finder finds each default mic's delay within one
// sample (PLAN §3.3 asks the same of the Setup assistant). It reports the
// peak of the impulse response, so a filter that delays the peak adds to
// the mic's delay: Mic 3's 6 kHz low-pass moves it 2 samples. The finder
// runs every 25 transforms on the last 65536 samples (1.4 s, 17
// transforms), so it has run three times on full data by 100 transforms.
void TestSimulated::measurementFindsEachDelay()
{
    engine::Context context;
    auto plugin = QSharedPointer<SimulatedPlugin>::create();
    context.audio().addPlugin(plugin);

    std::vector<std::shared_ptr<Measurement>> measurements;
    std::vector<Transforms> counters;
    std::vector<long> expected;
    for (unsigned int k = 1; k <= plugin->mics().size(); ++k) {
        auto measured = measure(context, k);
        measurements.push_back(measured.measurement);
        counters.push_back(measured.transforms);

        const auto &mic = plugin->mics()[k - 1];
        const auto h = impulseResponse(mic, 32768);
        const auto peak = std::max_element(h.begin(), h.end(), [](double a, double b) {
            return std::abs(a) < std::abs(b);
        }) - h.begin();
        expected.push_back(static_cast<long>(mic.delay) + static_cast<long>(peak));
    }
    auto allFound = [&]() {
        for (std::size_t k = 0; k < measurements.size(); ++k) {
            if (std::abs(estimated(measurements[k]) - expected[k]) > 1) {
                return false;
            }
        }
        return true;
    };
    QVERIFY(waitFor(counters, 100, allFound));
    for (std::size_t k = 0; k < measurements.size(); ++k) {
        const auto found = estimated(measurements[k]);
        QVERIFY2(std::abs(found - expected[k]) <= 1,
                 qPrintable(QString("mic %1: estimated %2, expected %3 samples")
                            .arg(k + 1).arg(found).arg(expected[k])));
        QVERIFY(!measurements[k]->property("error").toBool());
    }
}

// With its delay set, each mic's magnitude is its response. The default
// mics' filters, delays and gains, with 60 dB SNR instead of their noise
// (the coherence test covers noise). Per 1/3-octave band from 100 Hz to
// 10 kHz, the median over the band's bins of measured dB minus the
// response's dB.
//
// Why the median: the magnitude is the LPF average of each frame's
// |data| / |reference|, so a frame in which the reference nearly vanishes
// in one bin sends that bin up, whatever the error (noise, or the frame
// edges cutting the 80 Hz high-pass's long response). Such a bin can read
// 1 dB high (seen at 99.6 Hz on Mic 2), and a band at 100 Hz has only 8
// bins. The other bins scatter by about 0.05 dB at 100 Hz and 0.02 dB
// elsewhere, and all read 0.015 dB high from the averaging filter's gain
// (U16).
//
// Tolerance 0.1 dB, a requirement: well inside every feature this checks.
// The smallest is a 4 dB bump or dip, a 6 dB gain, a 3 dB corner; a mic on
// the wrong channel, or a wrong filter or gain, is off by far more. (A wrong
// delay hardly changes a magnitude ratio; measurementFindsEachDelay and the
// coherence test cover delays.)
void TestSimulated::transferFunctionIsTheMicsResponse()
{
    auto mics = SimulatedSignal::defaultMics(RATE);
    for (auto &mic : mics) {
        mic.noise = 0.001;
    }
    engine::Context context;
    auto plugin = QSharedPointer<SimulatedPlugin>::create(mics);
    context.audio().addPlugin(plugin);

    // 70 transforms: 5 until the 16384-sample frame holds only signal, then
    // the LPF average is within 0.01 dB of its final value after 50.
    std::vector<std::shared_ptr<Measurement>> measurements;
    std::vector<Transforms> counters;
    QElapsedTimer elapsed;
    elapsed.start();
    for (unsigned int k = 1; k <= mics.size(); ++k) {
        auto measured = measure(context, k, static_cast<int>(mics[k - 1].delay));
        measurements.push_back(measured.measurement);
        counters.push_back(measured.transforms);
    }
    QVERIFY(waitFor(counters, 70));
    QString why;
    if (!ranInRealTime(*plugin, elapsed.elapsed(), 70, &why)) {
        QSKIP(qPrintable("not real time on this build: " + why));
    }

    for (std::size_t k = 0; k < measurements.size(); ++k) {
        Shared::Source source(measurements[k]);
        source->lock();
        const auto bands = Bins(source).bands(3);
        float worst = 0, worstAt = 0;
        int checked = 0;
        std::vector<double> errors;
        for (const auto &band : bands) {
            const float centre = (band.start + band.end) / 2;
            if (centre < 100 || centre > 10000) {
                continue;
            }
            errors.clear();
            for (auto i : band.bins) {
                errors.push_back(source->magnitude(i)
                                 - osmtest::db20(std::abs(mics[k].response(source->frequency(i), RATE))));
            }
            std::sort(errors.begin(), errors.end());
            const auto middle = errors.size() / 2;
            const auto error = static_cast<float>(errors.size() % 2 ? errors[middle]
                                                  : (errors[middle - 1] + errors[middle]) / 2);
            if (!(std::abs(error) <= std::abs(worst))) {
                worst = error;
                worstAt = centre;
            }
            ++checked;
        }
        source->unlock();
        qInfo("%s: worst band %.3f dB at %.0f Hz", qPrintable(mics[k].name), double(worst), double(worstAt));
        QVERIFY(checked >= 19);
        QVERIFY2(std::abs(worst) <= 0.1, qPrintable(QString("%1: %2 dB at %3 Hz")
                                                    .arg(mics[k].name).arg(worst).arg(worstAt)));
    }
}

// Coherence follows the mic's noise. With noise as pink as the reference,
// the true coherence is 1 / sqrt(1 + (noise/gain)^2) at every frequency:
// 0.99995 at 40 dB SNR, 0.7071 at 0 dB.
//
// The estimator averages 21 overlapping frames (80 ms apart, 341 ms long,
// about 6 independent), which raises the expected squared coherence by up
// to (1 - g^2)^2 / n: for 0 dB SNR, 0.5 becomes at most 0.5625 (n = 4), and
// the mean of its square root is lower than the root of its mean. So the
// mean over 100 Hz - 10 kHz must lie in [0.65, 0.80]. At 40 dB it must be
// at least 0.995 (the SSE square-root estimate alone errs by up to 1e-3).
void TestSimulated::coherenceFollowsTheNoise()
{
    std::vector<Mic> mics(2);
    mics[0] = {"40 dB", 0, 1, 0.01, {}};
    mics[1] = {"0 dB", 0, 1, 1, {}};
    engine::Context context;
    auto plugin = QSharedPointer<SimulatedPlugin>::create(mics);
    context.audio().addPlugin(plugin);

    // 40 transforms: 5 to fill the frame, 21 to fill the coherence average.
    QElapsedTimer elapsed;
    elapsed.start();
    auto first = measure(context, 1), second = measure(context, 2);
    QVERIFY(waitFor({first.transforms, second.transforms}, 40));
    QString why;
    if (!ranInRealTime(*plugin, elapsed.elapsed(), 40, &why)) {
        QSKIP(qPrintable("not real time on this build: " + why));
    }
    const auto &clean = first.measurement;
    const auto &noisy = second.measurement;

    auto meanCoherence = [](const std::shared_ptr<Measurement> &m) {
        Shared::Source source(m);
        source->lock();
        double sum = 0;
        int count = 0;
        for (unsigned int i = 0; i < source->frequencyDomainSize(); ++i) {
            const auto f = source->frequency(i);
            if (f >= 100 && f <= 10000) {
                sum += source->coherence(i);
                ++count;
            }
        }
        source->unlock();
        return count ? sum / count : 0.0;
    };
    const double high = meanCoherence(clean), low = meanCoherence(noisy);
    qInfo("mean coherence: %.4f at 40 dB SNR, %.4f at 0 dB", high, low);
    QVERIFY(high >= 0.995);
    QVERIFY(low >= 0.65 && low <= 0.80);
}

QTEST_GUILESS_MAIN(TestSimulated)
#include "tst_simulated.moc"
